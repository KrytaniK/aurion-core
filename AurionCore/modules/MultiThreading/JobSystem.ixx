module;

#include "Aurion/Export.h"

#include <new>
#include <memory>
#include <optional>
#include <span>
#include <semaphore>
#include <latch>

export module Aurion.Multithreading:JobSystem;

import Aurion.Memory;

import :Thread;
import :StackFrame;
import :Fiber;

export namespace Aurion
{
  struct AURION_API JobSystemConfig
  {
    std::shared_ptr<IMemoryAllocator> allocator = nullptr;
    Vector<StackPoolSize> stack_sizes;
    u16 max_global_jobs = 1;
    u16 max_local_jobs= 0;
    u8 thread_count = 0;
  };

  // A collection of shared thread data
  struct AURION_API ThreadContext
  {
    std::counting_semaphore<>* work_available = nullptr; // Cross-thread job synchronization
    std::counting_semaphore<>* fiber_available = nullptr; // Cross-thread fiber synchronization
    std::atomic<bool>* shutdown_flag = nullptr; // Cross-thread synchronization
    Queue<Job>** worker_queues = nullptr; // An array of global queue addresses
    Queue<Fiber*>* ready_fibers = nullptr; // Fibers that are free to be used
    Queue<Fiber*>* waiting_fibers = nullptr; // High-priority in-progress fibers thatJob* job = self->job;
    size_t thread_count = 0;
    u32 max_global_jobs = 1;
    u32 max_local_jobs = 0;
  };

  static_assert(sizeof(ThreadContext) <= 64 && std::is_trivially_copyable_v<ThreadContext>);

  void ThreadWorkerFn(ThreadContext* context, size_t thread_index, std::latch* init_signal);

  class AURION_API JobSystem
  {
  private:
    inline static JobSystem* s_instance = nullptr;
    alignas(Fiber) inline static char k_fiber_tombstone_value = 1;

  public:
    inline static Fiber* const k_fiber_tombstone = reinterpret_cast<Fiber*>(&k_fiber_tombstone_value);

  public:
    // Per-Thread Global State
    inline static thread_local ThreadContext thread_context;
    inline static thread_local std::optional<Queue<Job>> global_queue;
    inline static thread_local std::optional<Queue<Job>> local_queue;
    inline static thread_local Fiber scheduling_fiber;
    inline static thread_local Fiber* current_fiber = nullptr;
    inline static thread_local Job* pending_submission = nullptr;

  public:
    static void Init(const JobSystemConfig& cfg);
    static void Shutdown();

    static JobSystem& Get();

    template<typename Fn, typename... Args>
    static Job CreateJob(Fn&& fn, Args&&... args);

    template<typename Fn, typename... Args>
    static bool SubmitFn(Fn&& fn, Args&&... args);

    static bool Submit(Job& job, Fiber::Counter* counter = nullptr);
    static bool Submit(Job&& job, Fiber::Counter* counter = nullptr);

  private:
    explicit JobSystem(const JobSystemConfig& cfg);
    ~JobSystem();

    JobSystemConfig m_config;
    Vector<ThreadContext> m_thread_contexts; // Shared thread data
    Vector<Thread> m_workers;
    Vector<Queue<Job>*> m_worker_queues;
    Vector<Fiber> m_fiber_pool;
    std::optional<Queue<Fiber*>> m_ready_fibers;
    std::optional<Queue<Fiber*>> m_waiting_fibers;
    std::counting_semaphore<> m_work_available;
    std::counting_semaphore<> m_fiber_available;
    std::atomic<bool> m_shutdown_flag;
    MemoryBlock m_stack_space;
  };

  template <typename Fn, typename ... Args>
  Job JobSystem::CreateJob(Fn&& fn, Args&&... args)
  {
    // Decay the function, converting it into a function pointer
    auto decayed = DecayFunction(std::forward<Fn>(fn), std::forward<Args>(args)...);
    using decayed_t = decltype(decayed);

    // Ensure the argument payload doesn't extend past the job payload size, has correct alignment, and is trivially copyable
    Job job;
    if constexpr (!(
        sizeof(decayed_t) <= sizeof(job.args) &&
        alignof(decayed_t) <= 16 &&
        std::is_trivially_copyable_v<decayed_t>
      )) return job;

    // If all checks out, wrap the function (and arguments) in a trampoline function
    job.func = [](void* data)
    {
      auto* function = static_cast<decayed_t*>(data);
      (*function)();
      std::destroy_at(function);
    };

    // And move the actual decayed function (with arguments) into the job payload
    ::new (static_cast<void*>(job.args)) decayed_t(std::move(decayed));

    // and return it
    return job;
  }

  template <typename Fn, typename ... Args>
  bool JobSystem::SubmitFn(Fn&& fn, Args&&... args)
  {
    return JobSystem::Submit(
      JobSystem::CreateJob(std::forward<Fn>(fn), std::forward<Args>(args)...)
    );
  }
}