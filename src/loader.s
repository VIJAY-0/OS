.set MAGIC, 0x1badb002
.set FLAGS, (1<<0 | 1<<1)
.set CHECKSUM, -(MAGIC + FLAGS)

.section .multiboot
    .long MAGIC
    .long FLAGS
    .long CHECKSUM


.section .text
.extern kernelMain
.extern callConstructors
.global loader


loader:
    mov $kernel_stack, %esp
    push %ebx            # preserve multiboot info pointer
    push %eax            # preserve multiboot magic
    call callConstructors
    pop %eax
    pop %ebx
    push %eax            # 2nd argument: multiboot magic
    push %ebx            # 1st argument: multiboot info pointer

    call kernelMain


_stop:
    cli
    hlt
    jmp _stop


.section .bss
.space 2*1024*1024; # 2 MiB
kernel_stack:

