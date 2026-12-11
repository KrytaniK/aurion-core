module;

#include <Aurion/Platform.h>
#include <Aurion/Log.h>

#include <cassert>
#include <stdexcept>
#include <cstdint>
#include <atomic>
#include <semaphore>

module Aurion.Multithreading;

namespace Aurion
{
  // Stack initialization for fibers differs per platform
  void Fiber::InitStack(Fiber& fiber)
  {
    #ifndef AURION_ARCH_X86_64
    throw std::runtime_error("[Fiber] Initialization Failed: Unsupported Architecture");
    #endif

    const uintptr_t top = AlignAddressDown(reinterpret_cast<uintptr_t>(fiber.sp), k_stack_align);
    StackFrame* frame = reinterpret_cast<StackFrame*>(top) - 1;

    // Fill in the stack frame for this fiber
    *frame = {};
    frame->rbx = reinterpret_cast<std::uintptr_t>(&fiber); // Smuggle the fiber into the stack frame
    frame->return_address = Fiber_Trampoline;

    // Then move the stack pointer
    fiber.sp = frame;
  }

  void Fiber::Entry(Fiber* self)
  {
    do
    {
      self->state.store(FiberState::Running, std::memory_order::release);

      // No point in doing anything if work isn't available
      if (!self->job)
      {
        self->state.store(FiberState::Ready, std::memory_order::release);
        Fiber::Switch(self, self->source);
      }

      // Copy the job details (is always trivial)
      // And invalidate the pointer
      Job job = *self->job;
      self->job = nullptr;

      // Perform any work provided
      if (job.func)
        job.func(job.args);

      self->state.store(FiberState::Finished, std::memory_order::release);

      // Post-Job Cleanup
      // ----------------

      // Decrement any provided counter. Only the job that takes the count
      //  to zero may wake the parked fiber.
      if (job.wait_list)
      {
        Fiber::Counter* counter = static_cast<Fiber::Counter*>(job.wait_list);
        const u32 prev = counter->value.fetch_sub(1, std::memory_order::acq_rel);

        // Only the job that takes the count to zero may wake the waiter.
        //  This claims the dependency for wake-up
        if (prev == 1)
        {
          // Claim the counter. If no fiber has registered as the waiter yet, the
          //  sentinel tells it not to park, and there's nothing left to do here.
          //  Don't touch the counter after this: it may live on the waiter's stack.
          Fiber* waiter = counter->dependency.exchange(nullptr, std::memory_order::acq_rel);
          if (waiter != nullptr)
          {
            // If the waiter is still switching away, its thread resumes it once
            //  the switch completes. Otherwise it is fully parked: queue it to resume.
            FiberState expected = FiberState::Parking;
            if (!waiter->state.compare_exchange_strong(expected, FiberState::Notified,
              std::memory_order::acq_rel, std::memory_order::acquire))
            {
              assert(expected == FiberState::Parked && "[Fiber] Woke a fiber that wasn't waiting");
              waiter->state.store(FiberState::Ready, std::memory_order::relaxed);
              JobSystem::thread_context.waiting_fibers->Push(waiter);
              JobSystem::thread_context.fiber_available->release();
            }
          }
        }
      }

      Fiber::Switch(self, self->source); // Relinquish control
    } while (true);
  }

  void Fiber::Switch(Fiber* from, Fiber* to)
  {
    // In the event that the current fiber wasn't
    //  switched to, always relinquish control to the
    //  scheduling fiber
    if (to == nullptr)
      to = &JobSystem::scheduling_fiber;

    to->source = from;
    Fiber_Switch(&from->sp, to->sp); // Native fiber-switching
  }

  void Fiber::WaitFor(Counter* counter)
  {
    if (counter->value.load() == 0)
      return;

    assert(JobSystem::current_fiber != nullptr && "[Fiber] WaitFor must be called from within a job");

    // Announce the intent to park before registering, so a completing job
    //  that sees this fiber as the waiter also sees the Parking state.
    JobSystem::current_fiber->state.store(FiberState::Parking, std::memory_order::release);

    // Register as the waiting fiber.
    Fiber* expected = nullptr;
    if (!counter->dependency.compare_exchange_strong(expected, JobSystem::current_fiber,
      std::memory_order::acq_rel, std::memory_order::acquire))
    {
      assert(expected != JobSystem::current_fiber && "[Fiber] Only one fiber may wait on a counter");
      JobSystem::current_fiber->state.store(FiberState::Running, std::memory_order::release);
      return;
    }

    // Switch back to the scheduling fiber
    Fiber::Switch(JobSystem::current_fiber, &JobSystem::scheduling_fiber);

    // Resumed: either from the waiting queue, or directly by the scheduler when
    //  it was notified mid-park
    JobSystem::current_fiber->state.store(FiberState::Running, std::memory_order::release);
  }

  void Fiber::Yield()
  {
    assert(JobSystem::current_fiber != nullptr);

    // Before yielding to other work, check the amount of work still available
    bool work_available = false;
    Queue<Job>** worker_queues = JobSystem::thread_context.worker_queues;
    for (size_t i = 0; i < JobSystem::thread_context.thread_count; i++)
      if (work_available = worker_queues[i]->Size() > 0; work_available)
        break;

    // If there aren't any jobs waiting in the queue, no yield necessary.
    if (!work_available)
      return;

    // Otherwise, this fiber needs to yield the thread to whatever work is available.
    Fiber::Counter counter(1);
    Job job; // Blank job with no work to perform
    job.wait_list = &counter;

    JobSystem::pending_submission = &job;

    // Park here until the counter reaches 0
    WaitFor(&counter);
  }
}
