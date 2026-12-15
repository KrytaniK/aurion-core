module;

#include <Aurion/Export.h>
#include <Aurion/Platform.h>

#include <functional>
#include <cstdio>
#include <memory>

#if defined(AURION_PLATFORM_LINUX)
#include <pthread.h>
#include <time.h>
#elif defined(AURION_PLATFORM_WINDOWS)
#include <windows.h> // For HANDLE & DWORD
#endif

export module Aurion.Multithreading:Thread;

import Aurion.Types;

export namespace Aurion
{
  // Decay-copy a function and its arguments
  template<typename Fn, typename... Args>
  auto DecayFunction(Fn&& fn, Args&&... args)
  {
    static_assert(std::is_invocable_v<std::decay_t<Fn>, std::decay_t<Args>...>, "Function is not invokable with these arguments.");

    return [fn = std::forward<Fn>(fn), ...args = std::forward<Args>(args)]() mutable
    {
      std::invoke(std::move(fn), std::move(args)...);
    };
  }

  typedef void(*ThreadRoutine)(void*);

  enum class AURION_API ThreadStatus : u8
  {
    Uninitialized = 0,
    Created = 1 << 0,
    Delayed = 1 << 1,
    Blocked = 1 << 2,
    Running = 1 << 3,
    Finished = 1 << 4,
    Joined  = 1 << 5,
    Moved  = 1 << 6,
  };

  class AURION_API Thread
  {
    struct ID
    {
#if defined(AURION_PLATFORM_LINUX)
      pthread_t handle = pthread_t();
#elif defined (AURION_PLATFORM_WINDOWS)
      HANDLE handle = nullptr;
      DWORD id = DWORD();
#endif
    };

  public:
    template<typename Fn, typename... Args>
    explicit Thread(Fn&& fn, Args&&... args);
    Thread();
    ~Thread();

    Thread(Thread&&) noexcept;
    Thread& operator=(Thread&&) noexcept;

    Thread(Thread&) = delete;
    Thread& operator=(Thread&) = delete;

    void Start();

    void SleepFor(u32 ms);
    void Join();

    void* GetNativeHandle();
    const ThreadStatus& GetStatus();

  private:
    ID m_desc;
    ThreadRoutine m_routine;
    void* m_arg;
    ThreadStatus m_status;
  };

#if defined(AURION_PLATFORM_LINUX)
  void* ThreadTrampoline(void* thread)
  {
    Thread* t = static_cast<Thread*>(thread);

    // TODO: Wait until thread reaches 'Created' State

    // Start the thread routine
    t->Start();

    return nullptr;
  };
#elif defined (AURION_PLATFORM_WINDOWS)
  unsigned __stdcall Thread_Trampoline(void* thread);
#endif

  template <typename Fn, typename ... Args>
  Thread::Thread(Fn&& fn, Args&&... args)
    : m_desc({}), m_routine(nullptr), m_arg(nullptr), m_status(ThreadStatus::Uninitialized)
  {
    auto decayed = DecayFunction(std::forward<Fn>(fn), std::forward<Args>(args)...);
    using decayed_t = decltype(decayed);

    // Ensure the function and args are trivially copyable
    if constexpr (!(std::is_trivially_copyable_v<decayed_t>))
      return;

    m_routine = [](void* data)
    {
      std::unique_ptr<decayed_t> function(static_cast<decayed_t*>(data));
      (*function)();
    };
    m_arg = new decayed_t(std::move(decayed));

    m_status = ThreadStatus::Created;

#if defined(AURION_PLATFORM_LINUX)
    const int result = pthread_create(&m_desc.handle, nullptr, ThreadTrampoline,this);
#elif defined (AURION_PLATFORM_WINDOWS)
    // TODO: Windows Impl
#endif

    if (result != 0)
      perror("[Linux Thread] Thread creation failed!");
  }


}
