
# Data Section
.section .data

# Defines

# Text Section
.section .text

# External Functions
.extern Fiber_Entry

.global Fiber_Switch
Fiber_Switch:
  # Save non-volatile registers, the caller already pushed the return address
  push %rbp
  push %rbx
  push %r12
  push %r13
  push %r14
  push %r15

  # Swap fiber stack spaces
  mov %rsp, (%rdi)        # (*from = rsp)  First arg points to the current fiber's stack space
  mov %rsi, %rsp          # (rsp = to)     The second arg points to the next fiber's stack space

  # Restore non-volatile registers
  pop %r15
  pop %r14
  pop %r13
  pop %r12
  pop %rbx
  pop %rbp
  ret

.global Fiber_Trampoline
Fiber_Trampoline:
  mov %rbx, %rdi            # Move the injected fiber into the arg1 register
  and $-16, %rsp            # 16 byte align
  call Fiber_Entry@PLT      # Call the fiber's entry point
  ret

.section .note.GNU-stack,"",@progbits
