module;

#include <Aurion/Export.h>

#include <type_traits>

export module Aurion.Multithreading:Job;

import Aurion.Types;

import :Thread;

export namespace Aurion
{
  struct alignas(64) AURION_API Job
  {
    alignas(16) u8 args[48] = {};
    ThreadRoutine func = nullptr;
    void* wait_list = nullptr;

    explicit operator bool() const { return func != nullptr; }
  };

  // Ensure the job structure can fit in a single cache-line
  static_assert(sizeof(Job) == 64 && std::is_trivially_copyable_v<Job>);
}