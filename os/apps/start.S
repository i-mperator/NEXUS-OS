.global _start
.text
_start:
    call main
    mov %eax,%edi
    mov $1,%eax
    int $0x80
    ud2
.section .note.GNU-stack,"",@progbits
