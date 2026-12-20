/* Position-independent entry for a single NEXUS raster function.
   Copied into the new file before the generated pixel function. */
#include "abi.h"
.section .rodata
.global raster_entry,raster_end
raster_entry:
    mov %edi,%r15d
    mov $FRAME_ADDR,%r14d
    xor %r13d,%r13d
row:
    xor %r12d,%r12d
column:
    mov %r12d,%edi
    mov %r13d,%esi
    mov %r15d,%edx
    call raster_end
    mov %al,(%r14)
    inc %r14
    inc %r12d
    cmp $FRAME_W,%r12d
    jb column
    inc %r13d
    cmp $FRAME_H,%r13d
    jb row
    mov $FRAME_ADDR,%edi
    mov $FRAME_SIZE,%esi
    mov $N_FRAME,%eax
    int $0x80
    mov %eax,%edi
    mov $N_EXIT,%eax
    int $0x80
    ud2
raster_end:
.section .note.GNU-stack,"",@progbits

/* Score functions produce one eight-bit chord per sixteenth note. */
.section .rodata
.global score_entry,score_end
score_entry:
    mov %edi,%r15d
    sub $SCORE_STEPS,%rsp
    xor %r12d,%r12d
1:
    mov %r12d,%edi
    mov %r15d,%esi
    call score_end
    mov %al,(%rsp,%r12)
    inc %r12d
    cmp $SCORE_STEPS,%r12d
    jb 1b
    mov %rsp,%rdi
    mov $SCORE_STEPS,%esi
    mov %r15d,%edx
    mov $N_SCORE,%eax
    int $0x80
    mov %eax,%edi
    mov $N_EXIT,%eax
    int $0x80
    ud2
score_end:

/* EBX holds the seed, R15D the frame index. Both scene modes see
 * identical events. draw owns the persistent surface. update/paint
 * receive only the state page and use the per-pixel loop. */
.section .rodata
.macro scene name, direct
.global \name\()_entry,\name\()_end
\name\()_entry:
    mov %edi,%ebx
    mov $N_WINDOW,%eax
    int $0x80
    cmp $-1,%rax
    je .Lerror\@
    shr $32,%rax
    mov %eax,%r15d
    xor %eax,%eax
.Lupdate\@:
    .if \direct
    mov $FRAME_ADDR,%edi
    .else
    mov $STATE_ADDR,%edi
    .endif
    mov %eax,%esi
    shr $32,%rax
    mov %eax,%r8d
    and $15,%r8d
    shr $4,%eax
    mov %eax,%r9d
    mov %r15d,%edx
    mov %ebx,%ecx
    .if \direct
    call draw_end
    .else
    .byte 0xe8
.global live_update_rel
live_update_rel:
    .long 0
    .endif
    test %eax,%eax
    jnz .Lstop\@
    .if !\direct
    mov $FRAME_ADDR,%r14d
    xor %r13d,%r13d
.Lline\@:
    xor %r12d,%r12d
.Lpixel\@:
    mov $STATE_ADDR,%edi
    mov %r12d,%esi
    mov %r13d,%edx
    mov %r15d,%ecx
    call live_end
    mov %al,(%r14)
    inc %r14
    inc %r12d
    cmp $VIEW_W,%r12d
    jb .Lpixel\@
    inc %r13d
    cmp $VIEW_H,%r13d
    jb .Lline\@
    .endif
    mov $FRAME_ADDR,%edi
    mov $VIEW_BYTES,%esi
    mov $N_PRESENT,%eax
    int $0x80
    cmp $-1,%rax
    je .Lerror\@
    inc %r15d
    jmp .Lupdate\@
.Lstop\@:
    xor %edi,%edi
    jmp .Ldone\@
.Lerror\@:
    mov $N_WRITE,%eax
    lea .Lmessage\@(%rip),%rdi
    mov $(.Lmessage_end\@-.Lmessage\@),%esi
    int $0x80
    mov $1,%edi
.Ldone\@:
    mov $N_EXIT,%eax
    int $0x80
    ud2
.Lmessage\@:
    .ascii "scene requires a graphical desktop"
.Lmessage_end\@:
\name\()_end:
.endm
scene live,0
scene draw,1

/* The kernel supplies a private copy of one user-selected document.
 * The second 8 KiB are zero-filled and become the candidate output. */
/* Two disjoint regions, initially zero. No document on a normal run. */
.global filter_entry,filter_end
filter_entry:
    mov %edi,%ebx
    mov $FRAME_ADDR,%edi
    mov $DOCUMENT_SIZE,%esi
    mov $N_DOCUMENT,%eax
    int $0x80
    cmp $DOCUMENT_SIZE,%rax
    ja .Lno_document
    mov %eax,%esi
    mov $FRAME_ADDR,%edi
    mov $(FRAME_ADDR+DOCUMENT_SIZE),%edx
    mov %ebx,%ecx
    call filter_end
    mov %eax,%esi
    mov $(FRAME_ADDR+DOCUMENT_SIZE),%edi
    mov $N_OUTPUT,%eax
    int $0x80
    test %rax,%rax
    setne %dil
    movzbl %dil,%edi
    jmp .Lfilter_exit
.Lno_document:
    mov $N_WRITE,%eax
    lea .Lfilter_message(%rip),%rdi
    mov $(.Lfilter_end-.Lfilter_message),%esi
    int $0x80
    mov $1,%edi
.Lfilter_exit:
    mov $N_EXIT,%eax
    int $0x80
    ud2
.Lfilter_message:
    .ascii "use filter PROGRAM INPUT [OUTPUT [number]]"
.Lfilter_end:
filter_end:
