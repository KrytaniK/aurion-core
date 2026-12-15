module;

#include "Aurion/Export.h"
#include "Aurion/Platform.h"

export module Aurion.Multithreading:StackFrame;

import Aurion.Types;

export namespace Aurion
{
  constexpr u32 k_stack_align = 16; // User-Allocated Stacks are 16-byte aligned

  struct AURION_API StackPoolSize
  {
    u32 size;
    u32 count;
  };

#if defined(AURION_ARCH_X86_64)
  // The stack layout at the top of an allocated stack frame.
  // Fields are ordered from low address (rsp) to high address (top of stack).
  struct alignas(k_stack_align) AURION_API StackFrame
  {
#if defined(AURION_PLATFORM_WINDOWS)
    // Callee-saved XMM registers (160 bytes)
    // Placed first so they sit at a 16-byte aligned offset if RSP is 16-byte aligned
    XmmReg xmm6;
    XmmReg xmm7;
    XmmReg xmm8;
    XmmReg xmm9;
    XmmReg xmm10;
    XmmReg xmm11;
    XmmReg xmm12;
    XmmReg xmm13;
    XmmReg xmm14;
    XmmReg xmm15;
#endif

    // Callee-saved General Purpose Registers (56 bytes)
    u64 r15 = 0;
    u64 r14 = 0;
    u64 r13 = 0;
    u64 r12 = 0;
#if defined(AURION_PLATFORM_WINDOWS)
    u64 rdi = 0; // Non-volatile on Windows
    u64 rsi = 0; // Non-volatile on Windows
#endif
    u64 rbx = 0;

    // Saved Base Pointer (8 bytes)
    u64 rbp = 0;

#if defined(AURION_PLATFORM_WINDOWS)
    // Alignment Padding (8 bytes)
    // Ensures that right before 'ret' pops return_address, RSP + 8 is 16-byte aligned.
    // (160 + 56 + 8 + 8 = 232 bytes; + 8 bytes ret_addr = 240 bytes, which is divisible by 16)
    u64 alignment_padding = 0;
#endif

    // Return Address / Entry Point (8 bytes)
    void (*return_address)() = nullptr;

#if defined(AURION_PLATFORM_WINDOWS)
    // Mandatory 32-Byte Shadow Space (Home Space)
    // The called function expects 32 bytes of scratch space directly above the return address
    u64 shadow_space[4];
#endif
  };
#endif
}