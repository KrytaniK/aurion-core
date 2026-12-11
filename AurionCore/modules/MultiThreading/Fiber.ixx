module;

#include <Aurion/Export.h>

#include <functional>
#include <atomic>
#include <memory>

export module Aurion.Multithreading:Fiber;

import Aurion.Types;

import :Thread;
import :Job;

export namespace Aurion
{
  // Ownership of a fiber's stack. Only the thread that owns a fiber may switch into it.
  //  Ready    : Not executing; owned by whichever queue holds it (ready pool or waiting queue)
  //  Running  : Executing on a worker thread
  //  Parking  : Called WaitFor and is switching away; its stack is still in use
  //  Parked   : Fully switched away (sp saved); owned by the counter it waits on
  //  Notified : Its counter completed while it was still Parking; the parking
  //             thread resumes it once the switch completes
  enum class AURION_API FiberState : u8
  {
    Ready,
    Running,
    Finished,
    Parking,
    Parked,
    Notified
  };

  // A context object that provides a user-allocated stack
  //  context to a specific unit of work (job).
  struct AURION_API Fiber
  {
    struct Counter
    {
      std::atomic<u32> value;
      std::atomic<Fiber*> dependency = nullptr;
    };

    static void InitStack(Fiber& fiber); // Initialize the stack space for a fiber
    static void Entry(Fiber* self); // A fiber's entry point (called from assembly)
    static void Switch(Fiber* from, Fiber* to);
    static void WaitFor(Counter* counter);
    static void Yield();

    Job* job = nullptr; // The job this fiber should perform under its context
    Fiber* source = nullptr; // The fiber that switched to this one
    void* sp = nullptr; // Stack Pointer (low address)
    u32 stack_size = 0;
    std::atomic<FiberState> state = FiberState::Ready;
  };

  extern "C"
  {
    // Exposed methods for external modules
    // --------------------------------

    // A wrapper for the Fiber's entry point
    AURION_API void Fiber_Entry(Fiber* self) { Fiber::Entry(self); };

    // Imports from other modules
    // --------------------------------

    // A trampoline function to start a Fiber's run loop
    AURION_API void Fiber_Trampoline();

    // A localized context-switch that doesn't involve the kernel.
    // Swaps the stack pointer from one fiber to another.
    AURION_API void Fiber_Switch(void** from, void* to);
  }
}
