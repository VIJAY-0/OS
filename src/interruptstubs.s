
.set IRQ_BASE, 0x20

.section .text

.extern _ZN16InterruptManager15HandleInterruptEhj


# Every stub pushes a dummy error code (unless the CPU already pushed one)
# and the interrupt vector, so int_bottom always sees the same frame:
#   [vector] [error code] [eip] [cs] [eflags] ...

.macro ExceptionStub num, has_error=0
.global exception_stub_\num
exception_stub_\num:
.if \has_error == 0
    pushl $0
.endif
    pushl $\num
    jmp int_bottom
.endm


.macro HandleInterruptRequest num
.global _ZN16InterruptManager26HandleInterruptRequest\num\()Ev
_ZN16InterruptManager26HandleInterruptRequest\num\()Ev:
    pushl $0
    pushl $\num + IRQ_BASE
    jmp int_bottom
.endm


ExceptionStub 0
ExceptionStub 1
ExceptionStub 2
ExceptionStub 3
ExceptionStub 4
ExceptionStub 5
ExceptionStub 6
ExceptionStub 7
ExceptionStub 8, 1      # double fault pushes an error code
ExceptionStub 9
ExceptionStub 10, 1     # invalid TSS
ExceptionStub 11, 1     # segment not present
ExceptionStub 12, 1     # stack-segment fault
ExceptionStub 13, 1     # general protection fault
ExceptionStub 14, 1     # page fault
ExceptionStub 15
ExceptionStub 16
ExceptionStub 17, 1     # alignment check
ExceptionStub 18
ExceptionStub 19
ExceptionStub 20
ExceptionStub 21, 1     # control protection
ExceptionStub 22
ExceptionStub 23
ExceptionStub 24
ExceptionStub 25
ExceptionStub 26
ExceptionStub 27
ExceptionStub 28
ExceptionStub 29, 1     # VMM communication exception
ExceptionStub 30, 1     # security exception
ExceptionStub 31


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
