module;

#include "Aurion/Log.h"

#include <cassert>
#include <memory>
#include <thread>
#include <latch>

module Aurion.Multithreading;

namespace Aurion
{
  void ThreadWorkerFn(ThreadContext* context, size_t thread_index, std::latch* init_signal)
  {
    // Attach thread context
    JobSystem::thread_context = *context;

    // Create this thread's job queues
    JobSystem::global_queue.emplace(JobSystem::thread_context.max_global_jobs);
    if (JobSystem::thread_context.max_local_jobs > 0)
      JobSystem::local_queue.emplace(JobSystem::thread_context.max_local_jobs);

    // Relay the location of the global queue back to the JobSystem
    JobSystem::thread_context.worker_queues[thread_index] = &JobSystem::global_queue.value();

    // Then notify the JobSystem that this thread is 'initialized'
    init_signal->count_down();

    do
    {
      // Wait until a fiber becomes available
      JobSystem::thread_context.fiber_available->acquire();

      // First, check the waiting queue for any in-progress work that needs to be resumed
      if (JobSystem::thread_context.waiting_fibers->Pop(&JobSystem::current_fiber))
      {
        JobSystem::current_fiber->state.store(FiberState::Running, std::memory_order::relaxed);
        Fiber::Switch(&JobSystem::scheduling_fiber, JobSystem::current_fiber);

        // If the resumed fiber has finished, move it to the ready queue, otherwise, assume it yielded
        //  again.
        FiberState expected = FiberState::Finished;
        if (JobSystem::current_fiber->state.compare_exchange_strong(expected, FiberState::Ready,
          std::memory_order::acq_rel, std::memory_order::acquire))
        {
          JobSystem::thread_context.ready_fibers->Push(JobSystem::current_fiber);
          JobSystem::thread_context.fiber_available->release();
        }

        // Invalidate the reference to the current fiber and loop again
        JobSystem::current_fiber = nullptr;
        continue;
      }

      // Pull a ready fiber, once available
      if (!JobSystem::thread_context.ready_fibers->Pop(&JobSystem::current_fiber))
        continue;

      // Wait until jobs become available
      JobSystem::thread_context.work_available->acquire();

      // Otherwise, attempt to pull a job from a queue
      //  Order: local, global, steal
      Job job;

      // First, try to find work in the local and global queues
      bool work_available = JobSystem::local_queue && JobSystem::local_queue->Pop(&job);
      work_available = work_available || JobSystem::global_queue->Pop(&job);

      // Then, attempt to work steal.
      //  It's possible that after one scan of the global queues, a job
      //  still exists somewhere, so keep scanning for a short period.
      const size_t thread_count = JobSystem::thread_context.thread_count;
      size_t try_count = 0;
      while (!work_available && try_count < thread_count &&
        !JobSystem::thread_context.shutdown_flag->load(std::memory_order::acquire))
      {
        // First, double-check this thread's global queue: work could be pushed to it
        //  while we're scanning
        work_available = JobSystem::global_queue->Pop(&job);

        // Then check all other queues
        size_t i = (thread_index + 1) % thread_count;
        while (!work_available && i != thread_index)
        {
          work_available = JobSystem::thread_context.worker_queues[i]->Pop(&job);
          i = (i + 1) % thread_count;
        }

        try_count++;
      }

      // If no work was found, release this fiber and continue
      if (!work_available)
      {
        JobSystem::thread_context.ready_fibers->Push(JobSystem::current_fiber);
        JobSystem::thread_context.fiber_available->release();
        continue;
      }

      // Switch fiber contexts and execute the job
      JobSystem::current_fiber->job = &job;

      while (JobSystem::current_fiber != nullptr)
      {
        Fiber::Switch(&JobSystem::scheduling_fiber, JobSystem::current_fiber);

        // Check the fiber's state after regaining control.

        // First, expect the fiber to be in a finished state
        // If it is, release it back to the fiber pool and invalidate the pointer
        FiberState expected = FiberState::Finished;
        if (JobSystem::current_fiber->state.compare_exchange_strong(expected, FiberState::Ready,
          std::memory_order::acq_rel, std::memory_order::acquire))
        {
          JobSystem::thread_context.ready_fibers->Push(JobSystem::current_fiber);
          JobSystem::thread_context.fiber_available->release();
          JobSystem::current_fiber = nullptr;
          continue;
        }

        // If the fiber was in the process of parking, attempt to park it.
        // If successful, invalidate the current fiber so it doesn't get re-used
        if (expected == FiberState::Parking &&
          JobSystem::current_fiber->state.compare_exchange_strong(expected, FiberState::Parked,
          std::memory_order::acq_rel, std::memory_order::acquire))
          JobSystem::current_fiber = nullptr;

        // If the fiber is neither in a parking or finished state, then the work it was waiting on
        //  must have completed: simply continue to switch back to that fiber
      }

      // If a fiber yielded, there's a pending submission for its continuation:
      //  Submit it and invalidate the pointer
      if (JobSystem::pending_submission)
      {
        JobSystem::Submit(*JobSystem::pending_submission);
        JobSystem::pending_submission = nullptr;
      }

    } while (!JobSystem::thread_context.shutdown_flag->load(std::memory_order::acquire));
  }

  void JobSystem::Init(const JobSystemConfig& cfg)
  {
    s_instance = new JobSystem(cfg);
  }

  void JobSystem::Shutdown()
  {
    delete s_instance;
    s_instance = nullptr;
  }

  JobSystem& JobSystem::Get()
  {
    if (s_instance == nullptr)
      throw std::runtime_error("[Job System] Invalid instance. Initialize with JobSystem::Init(const JobSystemConfig& cfg).");

    return *s_instance;
  }

  JobSystem::JobSystem(const JobSystemConfig& cfg)
    : m_config(cfg),
      m_thread_contexts(cfg.thread_count, cfg.allocator.get()),
      m_workers(cfg.thread_count, cfg.allocator.get()),
      m_worker_queues(cfg.thread_count, cfg.allocator.get()),
      m_fiber_pool(0, cfg.allocator.get()),
      m_work_available(0),
      m_fiber_available(0),
      m_shutdown_flag(false),
      m_stack_space(nullptr)
  {
    assert(cfg.max_global_jobs > 0 && "[Job System] Maximum global job count must be greater than 0");

    if (cfg.thread_count > std::thread::hardware_concurrency())
      AURION_WARN(
      "[Job System] Allocating %u threads with %u CPU cores. This may introduce context-switching overhead and cache thrashing.");

    // Determine how much stack space is required
    size_t stack_mem_reqs = 0;
    size_t fiber_count = 0;
    for (auto& [size, count] : cfg.stack_sizes)
    {
      stack_mem_reqs += count * size;
      fiber_count += count;
    }

    // Create a dedicated allocator if one wasn't provided
    if (!m_config.allocator)
      m_config.allocator = std::make_shared<StackAllocator>(stack_mem_reqs, k_stack_align);

    // Allocate enough memory for the stack space
    m_stack_space = m_config.allocator ?
      static_cast<MemoryBlock>(m_config.allocator->Allocate(stack_mem_reqs, k_stack_align)) :
      static_cast<MemoryBlock>(calloc(1, stack_mem_reqs));

    // Ensure the ready/waiting queues are available
    m_ready_fibers.emplace(fiber_count, cfg.allocator.get());
    m_waiting_fibers.emplace(fiber_count, cfg.allocator.get());

    // Then initialize all fibers with their respective stack space and mark them as ready
    size_t fiber_stack_offset = 0, fiber_idx = 0;
    m_fiber_pool.Resize(fiber_count);
    for (auto& [size, count] : cfg.stack_sizes)
    {
      for (u32 i = 0; i < count; i++)
      {
        Fiber& fiber = m_fiber_pool[fiber_idx++];
        fiber.stack_size = size;
        fiber.sp = m_stack_space + fiber_stack_offset + size;
        Fiber::InitStack(fiber);
        m_ready_fibers->Push(&fiber);

        fiber_stack_offset += size;
      }
    }
    m_fiber_available.release(static_cast<ptrdiff_t>(fiber_count));

    // Spin up all worker threads
    std::latch latch(cfg.thread_count);
    for (u8 i = 0; i < cfg.thread_count; i++)
    {
      ThreadContext& ctx = m_thread_contexts.EmplaceBack();
      m_worker_queues.PushBack(nullptr);

      ctx.thread_count = cfg.thread_count;
      ctx.work_available = &m_work_available;
      ctx.fiber_available = &m_fiber_available;
      ctx.shutdown_flag = &m_shutdown_flag;
      ctx.max_global_jobs = cfg.max_global_jobs;
      ctx.max_local_jobs = cfg.max_local_jobs;
      ctx.worker_queues = m_worker_queues.Data();
      ctx.ready_fibers = &m_ready_fibers.value();
      ctx.waiting_fibers = &m_waiting_fibers.value();

      m_workers.EmplaceBack(ThreadWorkerFn, &ctx, i, &latch);
    }

    // Wait for all threads to finish initialization
    latch.wait();
  }

  JobSystem::~JobSystem()
  {
    // Signal all threads to shutdown at a safe point
    m_shutdown_flag.store(true, std::memory_order::release);
    m_work_available.release(m_config.thread_count);

    // Wait for all threads to finish
    for (auto& thread : m_workers)
      thread.Join();

    // Free the stack space
    if (m_config.allocator)
      m_config.allocator->Free(m_stack_space);
  }

  bool JobSystem::Submit(Job& job, Fiber::Counter* counter)
  {
    JobSystem& js = JobSystem::Get();
    const size_t worker_count = js.m_workers.Size();

    // Determine the best-suited queue for this job, based on load
    size_t best_idx = 0;
    for (size_t i = 0; i < worker_count; i++)
      if (js.m_worker_queues[i]->Size() < js.m_worker_queues[best_idx]->Size())
        best_idx = i;

    // Then attach the delay and attempt to push the job to that queue
    if (counter != nullptr)
      job.wait_list = counter;

    const bool push_success = js.m_worker_queues[best_idx]->Emplace(job);

    // If the job was successfully added to a queue, wake up a worker thread to handle it
    if (push_success)
      js.m_work_available.release();

    return push_success;
  }

  bool JobSystem::Submit(Job&& job, Fiber::Counter* counter)
  {
    JobSystem& js = JobSystem::Get();
    const size_t worker_count = js.m_workers.Size();

    // Determine the best-suited queue for this job, based on load
    size_t best_idx = 0;
    for (size_t i = 0; i < worker_count; i++)
      if (js.m_worker_queues[i]->Size() < js.m_worker_queues[best_idx]->Size())
        best_idx = i;

    // Then attach the delay and attempt to push the job to that queue
    if (counter != nullptr)
      job.wait_list = counter;

    const bool push_success = js.m_worker_queues[best_idx]->Emplace(job);

    // If the job was successfully added to a queue, wake up a worker thread to handle it
    if (push_success)
      js.m_work_available.release();

    return push_success;
  }
}
