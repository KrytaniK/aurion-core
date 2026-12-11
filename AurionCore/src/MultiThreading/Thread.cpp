module;

#include <Aurion/Platform.h>

#include <cstdio>
#include <pthread.h>
#include <time.h>

module Aurion.Multithreading;

namespace Aurion
{
  Thread::Thread()
    : m_desc({}), m_routine(nullptr), m_arg(nullptr), m_status(ThreadStatus::Uninitialized)
  {
  }

  Thread::Thread(Thread&& other) noexcept
  {
    if (this == &other)
      return;

    this->m_desc = other.m_desc;
    this->m_status = other.m_status;
    this->m_routine = other.m_routine;
    this->m_arg = other.m_arg;

    other.m_status = ThreadStatus::Moved;
    other.m_routine = nullptr;
    other.m_arg = nullptr;
  }

  Thread& Thread::operator=(Thread&& other) noexcept
  {
    if (this == &other)
      return *this;

    this->m_desc = other.m_desc;
    this->m_status = other.m_status;
    this->m_routine = other.m_routine;
    this->m_arg = other.m_arg;

    other.m_status = ThreadStatus::Moved;
    other.m_routine = nullptr;
    other.m_arg = nullptr;

    return *this;
  }

  Thread::~Thread()
  {
    if (m_status == ThreadStatus::Joined)
      return;

    this->Join();
  }

  void Thread::Start()
  {
    if (m_status == ThreadStatus::Uninitialized || m_status == ThreadStatus::Joined)
      return;

    m_status = ThreadStatus::Running;
    m_routine(m_arg);
    m_status = ThreadStatus::Finished;
  }

  void Thread::SleepFor(u32 ms)
  {
    ThreadStatus cached = m_status;
    m_status = ThreadStatus::Delayed;

#if defined(AURION_PLATFORM_LINUX)
    struct timespec ts = { .tv_sec = 0, .tv_nsec = ms * 1000000};
    nanosleep(&ts, nullptr);
#elif defined (AURION_PLATFORM_WINDOWS)
    // TODO: Windows Impl
#endif

    m_status = cached;
  }

  void Thread::Join()
  {
    if (m_status == ThreadStatus::Uninitialized || m_status == ThreadStatus::Moved)
      return;

#if defined(AURION_PLATFORM_LINUX)
    if (pthread_join(m_desc.handle, nullptr) != 0)
      perror("[Linux Thread] Failed to join thread!");
#elif defined (AURION_PLATFORM_WINDOWS)
    // TODO: Windows Impl
#endif

    m_status = ThreadStatus::Joined;
  }

  void* Thread::GetNativeHandle()
  {
    // No native handle for uninitialized/joined threads
    if (m_status == ThreadStatus::Uninitialized || m_status == ThreadStatus::Joined)
      return nullptr;

    return &m_desc.handle;
  }

  const ThreadStatus& Thread::GetStatus()
  {
    return m_status;
  }
}