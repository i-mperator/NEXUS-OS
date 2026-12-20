/* QEMU PC, SeaBIOS. Read only occupied 32 KiB chunks below the EBDA. */
.section .text
.code16
.global _start
_start:
    cli
    ljmp $0,$real
real:
    xor %ax,%ax
    mov %ax,%ss
    mov $0x7c00,%sp
    mov %ax,%ds
    mov %ax,%es
    cld
    sti
    mov %dl,drive
read:
    mov $packet,%si
    mov drive,%dl
    mov $0x42,%ah
    int $0x13
    jc error
    addw $0x800,segment
    addw $64,lba
    cmpw $(1+OS_CHUNKS*64),lba
    jb read

    xor %ebx,%ebx
    mov $0x8000,%di
map:
    mov $0xe820,%eax
    mov $0x534d4150,%edx
    mov $24,%ecx
    movl $1,20(%di)
    int $0x15
    jc endmap
    cmp $0x534d4150,%eax
    jne error
    cmp $20,%ecx
    jb error
    add $24,%di
    cmp $0x8c00,%di
    jae error
    test %ebx,%ebx
    jnz map
endmap:
    mov %di,0x7ff0
    cli
    in $0x92,%al
    and $0xfe,%al
    or $2,%al
    out %al,$0x92

    /* Identity map the first and last GiB of 32-bit physical space.
       PDPT[1] reserved for 0x40000000 userspace. */
    cld
    xor %ax,%ax
    mov %ax,%es
    mov $0x1000,%di
    mov $0x2000,%cx
    rep stosw
    movl $0x2003,0x1000
    movl $0x3003,0x2000
    movl $0x4003,0x2018
    mov $0x3000,%di
    mov $0x83,%eax
    mov $512,%cx
pages:
    mov %eax,(%di)
    or $0xc0000018,%eax
    mov %eax,0x1000(%di)
    and $0x3fffffe7,%eax
    add $0x200000,%eax
    add $8,%di
    loop pages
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
    or $0x80010001,%eax
    mov %eax,%cr0
    ljmpl $8,$long_mode

error:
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
    mov $0x90000,%esp
    mov $0x10000,%eax
    call *%rax
2:  hlt
    jmp 2b
.org 510
.word 0xaa55
