#include <gtest/gtest.h>

#include <Aurion/Log.h>

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <thread>

import Aurion.Multithreading;

import Aurion.Types;
import Aurion.Memory;

using namespace Aurion;

// -------------------------------------------------------------------------
// ----- Fiber Tests--------------------------------------------------------
// -------------------------------------------------------------------------

TEST(FiberTest, StackIsCorrectlyInitialized)
{
  constexpr size_t stack_size = 4 * 1024;
  u8 stack[stack_size]; // 4KiB stack
  Fiber test_fiber;
  test_fiber.sp = stack + (stack_size);
  test_fiber.stack_size = stack_size;

  void* top = test_fiber.sp;
  Fiber::InitStack(test_fiber);

  // After initialization, the stack pointer should have moved downward
  EXPECT_LT(test_fiber.sp, top);

  const uintptr_t sp = reinterpret_cast<uintptr_t>(test_fiber.sp);
  const uintptr_t aligned_sp = AlignAddressDown(reinterpret_cast<uintptr_t>(test_fiber.sp), k_stack_align);

  // The stack pointer should also be aligned as intended
  EXPECT_EQ(sp, aligned_sp);
}

TEST(FiberTest, FiberSwitchSucceeds)
{
  Fiber this_fiber;

  constexpr size_t stack_size = 4 * 1024;
  u8 stack[stack_size]; // 4KiB stack
  Fiber test_fiber;
  test_fiber.sp = stack + (stack_size);
  test_fiber.stack_size = stack_size;
  Fiber::InitStack(test_fiber);

  // Without a job to perform, this function should regain control
  //  immediately
  Fiber::Switch(&this_fiber, &test_fiber);

  // After regaining control, this fiber should have a stack pointer
  EXPECT_NE(this_fiber.sp, nullptr);
}

// ------------------------------------------------------------------------------
// ----- Job System Tests--------------------------------------------------------
// ------------------------------------------------------------------------------
// Note: Shutdown() doesn't drain queued work, so every test waits (with a
//  deadline) for its jobs to finish before shutting down. Assertions use
//  EXPECT_* so Shutdown() always runs and no workers leak into later tests.

TEST(JobSystemTest, LifecycleInitGetShutdown)
{
  EXPECT_THROW(JobSystem::Get(), std::runtime_error);

  JobSystemConfig config;
  config.thread_count = 4;
  config.max_global_jobs = 1;
  config.stack_sizes.PushBack({ .size = 4 * 1024, .count = 60 });

  EXPECT_NO_THROW(JobSystem::Init(config));
  EXPECT_NO_THROW(JobSystem::Get());
  EXPECT_NO_THROW(JobSystem::Shutdown());

  EXPECT_THROW(JobSystem::Get(), std::runtime_error);
}

TEST(JobSystemTest, CreateJobRejectsInvalidPayloads)
{
  // Fits in the 48-byte payload and is trivially copyable
  Job valid = JobSystem::CreateJob([](int* value) { *value += 1; }, static_cast<int*>(nullptr));
  EXPECT_TRUE(static_cast<bool>(valid));

  // 56 bytes of arguments: too large for the payload
  Job oversized = JobSystem::CreateJob([](u64, u64, u64, u64, u64, u64, u64) {}, 1ull, 2ull, 3ull, 4ull, 5ull, 6ull, 7ull);
  EXPECT_FALSE(static_cast<bool>(oversized));

  // Small enough, but not trivially copyable
  Job non_trivial = JobSystem::CreateJob([](Vector<int>) {}, Vector<int>(4));
  EXPECT_FALSE(static_cast<bool>(non_trivial));
}

TEST(JobSystemTest, ManyJobsRunExactlyOnceAcrossThreads)
{
  constexpr u32 job_count = 2000;

  JobSystemConfig config;
  config.thread_count = 4;
  config.max_global_jobs = 16;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 8 });  // Fewer fibers than jobs: fibers must be recycled
  config.stack_sizes.PushBack({ .size = 32 * 1024, .count = 8 });  // Multiple stack size classes

  JobSystem::Init(config);

  std::atomic<u64> index_sum = 0;
  std::atomic<u32> run_count = 0;

  // Submit more jobs than the queues can hold, retrying whenever they're full
  for (u32 i = 0; i < job_count; i++)
    while (!JobSystem::SubmitFn([](std::atomic<u64>* sum, std::atomic<u32>* count, u32 index)
      {
        sum->fetch_add(index);
        count->fetch_add(1);
      }, &index_sum, &run_count, i))
      std::this_thread::yield();

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  while (run_count.load() < job_count && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  JobSystem::Shutdown();

  // Every job ran, and none ran twice
  EXPECT_EQ(run_count.load(), job_count);
  EXPECT_EQ(index_sum.load(), static_cast<u64>(job_count) * (job_count - 1) / 2);
}

TEST(JobSystemTest, SubmitFailsWhenQueuesAreFull)
{
  JobSystemConfig config;
  config.thread_count = 1;
  config.max_global_jobs = 1;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 2 });

  JobSystem::Init(config);

  std::atomic<bool> gate_started = false;
  std::atomic<bool> gate_released = false;
  std::atomic<int> run_count = 0;

  // Occupy the only worker so the queue can be filled deterministically
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<bool>* started, std::atomic<bool>* released)
  {
    started->store(true);
    while (!released->load())
      std::this_thread::yield();
  }, &gate_started, &gate_released));

  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!gate_started.load() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();
  EXPECT_TRUE(gate_started.load());

  Job job = JobSystem::CreateJob([](std::atomic<int>* count) { count->fetch_add(1); }, &run_count);
  EXPECT_TRUE(JobSystem::Submit(job));   // Fills the single slot
  EXPECT_FALSE(JobSystem::Submit(job));  // Rejected: queue is full

  gate_released.store(true);

  deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (run_count.load() < 1 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  JobSystem::Shutdown();

  // Only the accepted job ran
  EXPECT_EQ(run_count.load(), 1);
}

TEST(JobSystemTest, WaitForResumesAfterChildJobs)
{
  JobSystemConfig config;
  config.thread_count = 1;  // Single worker: the parent must park for the children to run at all
  config.max_global_jobs = 4;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 4 });

  JobSystem::Init(config);

  std::atomic<int> children_done = 0;
  std::atomic<int> seen_by_parent = -1;

  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<int>* done, std::atomic<int>* seen)
  {
    Fiber::Counter counter{ 3 };
    for (int i = 0; i < 3; i++)
      JobSystem::Submit(JobSystem::CreateJob([](std::atomic<int>* d) { d->fetch_add(1); }, done), &counter);

    Fiber::WaitFor(&counter);

    // Resumed: every child must have finished by now
    seen->store(done->load());
  }, &children_done, &seen_by_parent));

  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (seen_by_parent.load() == -1 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  JobSystem::Shutdown();

  EXPECT_EQ(children_done.load(), 3);
  EXPECT_EQ(seen_by_parent.load(), 3);
}

TEST(JobSystemTest, WaitForOnCompletedCounterKeepsFiber)
{
  JobSystemConfig config;
  config.thread_count = 1;
  config.max_global_jobs = 1;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 1 });  // Single fiber: a leak starves the next job

  JobSystem::Init(config);

  std::atomic<int> run_count = 0;

  // WaitFor on an already-finished counter must return immediately without parking
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<int>* count)
  {
    Fiber::Counter counter{ 0 };
    Fiber::WaitFor(&counter);
    count->fetch_add(1);
  }, &run_count));

  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (run_count.load() < 1 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  // The only fiber must be back in the pool for this job to run
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<int>* count) { count->fetch_add(1); }, &run_count));

  deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (run_count.load() < 2 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  JobSystem::Shutdown();

  EXPECT_EQ(run_count.load(), 2);
}

TEST(JobSystemTest, YieldRunsQueuedWorkBeforeResuming)
{
  JobSystemConfig config;
  config.thread_count = 1;
  config.max_global_jobs = 4;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 4 });

  JobSystem::Init(config);

  std::atomic<bool> gate_started = false;
  std::atomic<bool> gate_released = false;
  std::atomic<int> step = 0;
  int a_before = -1, a_after = -1, b_step = -1;

  // Hold the worker until both jobs are queued, so the ordering is deterministic
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<bool>* started, std::atomic<bool>* released)
  {
    started->store(true);
    while (!released->load())
      std::this_thread::yield();
  }, &gate_started, &gate_released));

  auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!gate_started.load() && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();
  EXPECT_TRUE(gate_started.load());

  // A: yields while B is queued
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<int>* s, int* before, int* after)
  {
    *before = s->fetch_add(1);
    Fiber::Yield();
    *after = s->fetch_add(1);
  }, &step, &a_before, &a_after));

  // B: should run while A is yielded
  EXPECT_TRUE(JobSystem::SubmitFn([](std::atomic<int>* s, int* out)
  {
    *out = s->fetch_add(1);
  }, &step, &b_step));

  gate_released.store(true);

  deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (step.load() < 3 && std::chrono::steady_clock::now() < deadline)
    std::this_thread::yield();

  JobSystem::Shutdown();

  EXPECT_EQ(a_before, 0);
  EXPECT_EQ(b_step, 1);
  EXPECT_EQ(a_after, 2);
}

TEST(JobSystemTest, WaitForIsSafeAcrossThreads)
{
  // Many parents park on stack-allocated counters while their children complete
  //  on other workers. Exercises the window between a parent registering as the
  //  waiter and its stack being saved, and the counter's lifetime after wake-up.
  constexpr int k_parents = 64;
  constexpr int k_children = 4;
  constexpr int k_rounds = 50;

  JobSystemConfig config;
  config.thread_count = 4;
  config.max_global_jobs = 512;
  config.stack_sizes.PushBack({ .size = 16 * 1024, .count = 256 });

  JobSystem::Init(config);

  std::atomic<int> children_done = 0;
  std::atomic<int> parents_done = 0;
  std::atomic<int> mismatches = 0;

  for (int round = 0; round < k_rounds; round++)
  {
    const int target = (round + 1) * k_parents;
    for (int p = 0; p < k_parents; p++)
    {
      while (!JobSystem::SubmitFn([](std::atomic<int>* children, std::atomic<int>* parents, std::atomic<int>* bad)
      {
        std::atomic<int> local = 0;
        Fiber::Counter counter{ k_children };
        for (int c = 0; c < k_children; c++)
          while (!JobSystem::Submit(JobSystem::CreateJob([](std::atomic<int>* l, std::atomic<int>* d)
          {
            l->fetch_add(1);
            d->fetch_add(1);
          }, &local, children), &counter))
            std::this_thread::yield();

        Fiber::WaitFor(&counter);

        if (local.load() != k_children)
          bad->fetch_add(1);
        parents->fetch_add(1);
      }, &children_done, &parents_done, &mismatches))
        std::this_thread::yield();
    }

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (parents_done.load() < target && std::chrono::steady_clock::now() < deadline)
      std::this_thread::yield();
    ASSERT_EQ(parents_done.load(), target) << "Stalled in round " << round;
  }

  JobSystem::Shutdown();

  EXPECT_EQ(mismatches.load(), 0);
  EXPECT_EQ(children_done.load(), k_parents * k_children * k_rounds);
}
