# BIOS hard disk. Three 32 KiB transfers, each inside a 64 KiB window.
.section .text
.code16
.global _start
_start:
    cli
    ljmp $0, $real
real:
    xor %ax,%ax
    mov %ax,%ds
    mov %ax,%es
    mov %ax,%ss
    mov $0x7c00,%sp
    mov %dl,drive
    sti
load:
    mov $packet,%si
    mov drive,%dl
    mov $0x42,%ah
    int $0x13
    jc disk_error
    addw $0x800,segment
    addw $64,lba
    cmpw $193,lba
    jb load
    mov $0x13,%ax
    int $0x10
    cli
    cld
    xor %ax,%ax
    mov %ax,%es
    mov $0x1000,%di
    mov $0x1800,%cx
    rep stosw
    movl $0x2003,0x1000
    movl $0x3003,0x2000
    movl $0x83,0x3000
    lgdt descriptor
    mov $0x20,%eax
    mov %eax,%cr4
    mov $0x1000,%eax
    mov %eax,%cr3
    mov $0xc0000080,%ecx
    rdmsr
    or $0x100,%eax
    wrmsr
    mov %cr0,%eax
    or $0x80000001,%eax
    mov %eax,%cr0
    ljmpl $8,$long_mode

disk_error:
    mov $0x0e45,%ax
    int $0x10
    cli
1:  hlt
    jmp 1b

.align 8
packet:
    .byte 16,0
    .word 64,0
segment:
    .word 0x1000
lba:
    .quad 1
drive: .byte 0
.align 8
gdt:
    .quad 0,0x00af9a000000ffff,0x00cf92000000ffff
descriptor:
    .word 23
    .long gdt

.code64
long_mode:
    mov $16,%ax
    mov %ax,%ss
    mov %ax,%ds
    mov %ax,%es
    mov $0x80000,%esp
    mov $0x10000,%eax
    call *%rax
2:  hlt
    jmp 2b
.org 510
.word 0xaa55
