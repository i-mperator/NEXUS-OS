#pragma once
/* One-pass NEX code generator. Unmaterialized operands only describe
 * literals, stack slots or flags. Any operand with effects is evaluated
 * immediately, in source order. The accumulator is EAX. */
typedef struct {
    Type type;
    enum {ACCUMULATOR,LITERAL,LOCAL,FLAGS} form;
    unsigned value;
} Operand;
static Operand reg(Type type) {return (Operand){type,ACCUMULATOR,0};}
static void emit(unsigned n) {
    if (pos>=LIMIT) fail("output larger than 8192 bytes");
    output[pos++]=(uint8_t)n;
}
static void dword(unsigned n) {for(int i=0;i<4;i++) {emit(n);n>>=8;}}
static void pair(unsigned a,unsigned b) {emit(a);emit(b);}
static void constant(unsigned value) {
    if (!value) pair(0x31,0xc0);
    else {emit(0xb8);dword(value);}
}
static unsigned hole(void) {unsigned at=pos;dword(0);return at;}
static void patch(unsigned where,unsigned dest) {
    unsigned save=pos;
    pos=where;dword(dest-(where+4));pos=save;
}
static void jump_to(unsigned op,unsigned target) {
    emit(op);
    unsigned patch_at=hole();
    patch(patch_at,target);
}
/* While the destination is unknown, the rel32 field stores the offset
 * of the preceding jump. Offset zero is inside the ELF header. */
static void chain_jump(unsigned *head) {
    emit(0xe9);
    unsigned here=pos;
    dword(*head);
    *head=here;
}
static void resolve(unsigned head) {
    while (head) {
        unsigned previous=0;
        for (int i=3;i>=0;i--) previous=previous*256+output[head+i];
        patch(head,pos);
        head=previous;
    }
}
/* ModRM with rbp-relative displacement. Slot 31 still fits as -128. */
static void local(unsigned opcode,unsigned field,unsigned slot) {
    unsigned offset=4*(slot+1);
    pair(opcode,(offset<=128?0x45:0x85)|(field<<3));
    if (offset<=128) emit(-offset);else dword(-offset);
}
static void read_slot(unsigned slot) {local(0x8b,0,slot);}
static void store_slot(unsigned slot) {local(0x89,0,slot);}
static void load(Operand x) {
    switch (x.form) {
    case ACCUMULATOR:break;
    case LITERAL:constant(x.value);break;
    case LOCAL:read_slot(x.value);break;
    case FLAGS:
        pair(0x0f,0x90|x.value);emit(0xc0); // setcc al
        pair(0x0f,0xb6);emit(0xc0);          // movzx eax, al
        break;
    }
}
static unsigned false_branch(Operand x) {
    if (x.form==FLAGS) pair(0x0f,0x80|(x.value^1));
    else {
        load(x);
        pair(0x85,0xc0);pair(0x0f,0x84);
    }
    return hole();
}
static int signed_byte(unsigned n) {return n+128u<256u;}
static void immediate(unsigned group,unsigned n) {
    if (group==7 && !n) pair(0x85,0xc0); // test eax,eax
    else if (signed_byte(n)) {pair(0x83,0xc0|(group<<3));emit(n);}
    else {emit(0x05|(group<<3));dword(n);}
}
static unsigned shift_field(unsigned op,Type t) {
    return op==SHL?0xe0:t==I32?0xf8:0xe8;
}
static void shift(unsigned op,unsigned count,Type t) {
    unsigned field=shift_field(op,t);
    count&=31;
    if (count==1) pair(0xd1,field);
    else if (count) {pair(0xc1,field);emit(count);}
}
static void div_reg(unsigned op,Type t) {
    if (t==I32) {emit(0x99);pair(0xf7,0xf9);} // cdq; idiv ecx
    else {pair(0x31,0xd2);pair(0xf7,0xf1);}
    if (op=='%') pair(0x89,0xd0);
}
/* The stack contains numerator and denominator, EAX holds the fallback.
 * A zero denominator preserves EAX. Never issue idiv with divisor -1. */
static void dynamic_division(unsigned op,Type t) {
    pair(0x59,0x5a); // pop rcx; pop rdx
    pair(0x85,0xc9);
    pair(0x0f,0x84);
    unsigned done=hole(),end=0;
    pair(0x89,0xd0);
    if (t==I32) {
        pair(0x83,0xf9);emit(0xff); // cmp ecx, -1
        pair(0x75,7); // jne over neg/xor and jmp rel32
        if (op=='/') pair(0xf7,0xd8);
        else pair(0x31,0xc0);
        emit(0xe9);end=hole();
    }
    div_reg(op,t);
    if (end) patch(end,pos);
    patch(done,pos);
}
/* The grammar already guarantees a nonzero constant divisor. */
static void divide(unsigned op,unsigned by,Type t) {
    if (t==I32 && (by==1 || by==UINT32_MAX)) {
        // INT_MIN / -1 would raise #DE. neg has the required wrap.
        if (op=='%') constant(0);
        else if (by!=1) pair(0xf7,0xd8);
        return;
    }
    if (t==INTEGER && !(by&(by-1))) {
        if (op=='%') immediate(4,by-1);
        else shift(SHR,__builtin_ctz(by),INTEGER);
        return;
    }
    emit(0xb9);dword(by); // mov ecx, by
    div_reg(op,t);
}
static void multiply(Operand b) {
    if (b.form==LITERAL) {
        unsigned n=b.value;
        if (!n) constant(0);
        else if (!(n&(n-1))) shift(SHL,__builtin_ctz(n),INTEGER);
        else if (signed_byte(n)) {pair(0x6b,0xc0);emit(n);}
        else {pair(0x69,0xc0);dword(n);}
    } else {
        emit(0x0f);
        if (b.form==LOCAL) local(0xaf,0,b.value);
        else pair(0xaf,0xc1);
    }
}
static Operand binary(unsigned op,Operand b,Type t) {
    /* A deferred right operand emitted no code. Discard just our speculative
     * push. For a computed operand preserve EAX across arbitrary inner calls. */
    if (b.form==LOCAL || b.form==LITERAL) pos--;
    else {pair(0x89,0xc1);emit(0x58);}
    unsigned group;
    switch (op) {
    case SHL:case SHR:
        if (b.form==LITERAL) shift(op,b.value,t);
        else {
            if (b.form==LOCAL) local(0x8b,1,b.value);
            pair(0xd3,shift_field(op,t));
        }
        return reg(t);
    case '*':multiply(b);return reg(t);
    case '/':case '%':divide(op,b.value,t);return reg(t);
    case '+':group=0;break;
    case '|':group=1;break;
    case '&':group=4;break;
    case '-':group=5;break;
    case '^':group=6;break;
    default:group=7;break;
    }
    unsigned opcode=0x03|(group<<3);
    if (b.form==LITERAL) immediate(group,b.value);
    else if (b.form==LOCAL) local(opcode,0,b.value);
    else pair(opcode,0xc1);
    if (group!=7) return reg(t);
    unsigned cc=op==EQ?4:op==NE?5:
        t==I32?(op=='<'?12:op=='>'?15:op==LE?14:13):
               (op=='<'?2:op=='>'?7:op==LE?6:3);
    return (Operand){BOOLEAN,FLAGS,cc};
}
