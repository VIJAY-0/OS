
.set IRQ_BASE, 0x20

.section .text

.extern _ZN16InterruptManager15HandleInterruptEhj


# Every stub pushes a dummy error code (unless the CPU already pushed one)
# and the interrupt vector, so int_bottom always sees the same frame:
#   [vector] [error code] [eip] [cs] [eflags] ...

.macro HandleInterruptRequest num
.global _ZN16InterruptManager26HandleInterruptRequest\num\()Ev
_ZN16InterruptManager26HandleInterruptRequest\num\()Ev:
    pushl $0
    pushl $\num + IRQ_BASE
    jmp int_bottom
.endm


HandleInterruptRequest 0x00
HandleInterruptRequest 0x01
HandleInterruptRequest 0x0C

int_bottom:

    # save registers
    pusha
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs

    # C++ handler: HandleInterrupt(vector, framePointer)
    pushl %esp
    pushl 52(%esp)       # vector sits above the saved register frame
    call _ZN16InterruptManager15HandleInterruptEhj
    mov %eax, %esp       # switch stack back (return value is the frame pointer)

    # restore registers
    pop %gs
    pop %fs
    pop %es
    pop %ds
    popa

    addl $8, %esp        # drop vector and error code
    iret


.global _ZN16InterruptManager15InterruptIgnoreEv
_ZN16InterruptManager15InterruptIgnoreEv:

    iret
