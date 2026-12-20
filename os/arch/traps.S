/* GPR-only SysV kernel. All gates clear IF, only IRQ0 is unmasked.
   A trap from CPL3 ends the current slice and returns its frame to C. */
.text
.code64
.altmacro
.macro stub n
isr_\n:
    .if !(\n==8 || (\n>=10 && \n<=14) || \n==17 || \n==21 || \n==29 || \n==30)
        pushq $0
    .endif
    pushq $\n
    jmp common
.endm
.set n,0
.rept 256
    stub %n
    .set n,n+1
.endr

.section .rodata
.balign 8
.global stubs
stubs:
.macro record n
    .quad isr_\n
.endm
.set n,0
.rept 256
    record %n
    .set n,n+1
.endr

.bss
.balign 8
resume_sp: .quad 0
.text
common:
    cld
    push %rax
    push %rcx
    push %rdx
    push %rbx
    push %rbp
    push %rsi
    push %rdi
    push %r8
    push %r9
    push %r10
    push %r11
    push %r12
    push %r13
    push %r14
    push %r15
    testb $3,144(%rsp)
    jnz from_user
    mov %rsp,%rdi
    mov %rsp,%rbx
    and $-16,%rsp
    call kernel_trap
    mov %rbx,%rsp
restore:
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %r11
    pop %r10
    pop %r9
    pop %r8
    pop %rdi
    pop %rsi
    pop %rbp
    pop %rbx
    pop %rdx
    pop %rcx
    pop %rax
    add $16,%rsp
    iretq

.global arch_run
arch_run:
    push %rbp
    push %rbx
    push %r12
    push %r13
    push %r14
    push %r15
    mov %rsp,resume_sp(%rip)
    mov %rsi,%cr3
    mov $27,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %rdi,%rsp
    jmp restore
from_user:
    mov $0x1000,%eax
    mov %rax,%cr3
    mov $16,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %rsp,%rax
    mov resume_sp(%rip),%rsp
    pop %r15
    pop %r14
    pop %r13
    pop %r12
    pop %rbx
    pop %rbp
    ret
.section .note.GNU-stack,"",@progbits
