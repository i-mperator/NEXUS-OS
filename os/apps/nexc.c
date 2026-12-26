/* Native NEX bootstrap compiler. Runs at CPL3 with an explicit project
 * root and one output. No access to kernel memory or ports. */
#include "api.h"
#include "elf.h"

enum { LIMIT=8192, SLOTS=64, MAX_NESTING=32, FUNCTIONS=32, ARGS=6,
       ID=256, NUMBER, STRING, EQ, NE, LE, GE, SHL, SHR, AND, OR, RANGE, ARROW, FAT_ARROW };
typedef enum {INTEGER,BOOLEAN,BUFFER,I32,BARE,RECORD} Type;
typedef struct {unsigned start,len;} Word;
typedef struct {Word name;Type type;int readonly;} Variable;
typedef struct {
    Word name;
    Type args[ARGS],result;
    unsigned offset,count,calls,begin,end;
    uint8_t constants,records;
} Function;
_Static_assert(FUNCTIONS==32,"call graph bit mask");
static Function functions[FUNCTIONS];
static unsigned count,peak,instrument;
#define source ((const char *)(uintptr_t)MODULE_BASE)
static Word modules[MODULE_LIMIT];
static unsigned loaded,joined;
static uint8_t output[LIMIT];
static uint8_t quoted[LIMIT];
static unsigned index_,end_,start,pos,token,num,locals,depth;
static Variable vars[SLOTS];

static _Noreturn void fail_at(const char *msg,unsigned offset) {
    unsigned line=1,column=1,n=0;
    unsigned slot=offset/MODULE_STRIDE,base=slot*MODULE_STRIDE;
    for (unsigned i=base;i<offset;i++) {
        if (source[i]=='\n') {line++;column=1;}
        else if ((source[i]&0xc0)!=0x80) column++;
    }
    while (msg[n]) n++;
    if (slot) call(N_WRITE,(uintptr_t)(source+modules[slot-1].start),modules[slot-1].len,0);
    number("NEXC line ",line);
    number("column ",column);
    say(msg);
    call(N_DIAG,(uintptr_t)msg,n,((uint64_t)slot<<32)|(offset-base));
    call(N_EXIT,1,0,0);
    __builtin_unreachable();
}
static _Noreturn void fail(const char *msg) {fail_at(msg,start);}
static int digit(char c) {
    if (c>='0' && c<='9') return c-'0';
    if (c>='a' && c<='f') return c-'a'+10;
    if (c>='A' && c<='F') return c-'A'+10;
    return -1;
}
static int alpha(char c) {return (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';}
static char look(unsigned i) {return i<end_?source[i]:0;}
static void lex(void) {
    for (;;) {
        char c=look(index_);
        if (c=='/' && look(index_+1)=='/') {
            while(index_<end_ && source[index_]!='\n') index_++;
        } else if (c==' ' || c=='\n' || c=='\r' || c=='\t') {
            index_++;
        } else break;
    }
    start=index_;
    char c=look(index_);
    if (!c) {token=0;return;}
    index_++;
    if (c=='"' || c=='\'') {
        num=0;
        while (look(index_)!=c) {
            unsigned char v=look(index_++);
            if (!v || v=='\r' || v=='\n') fail("expected quoted literal");
            if (v=='\\') {
                v=look(index_++);
                if (v=='n') v='\n';
                else if (v=='r') v='\r';
                else if (v=='t') v='\t';
                else if (v=='0') v=0;
                else if (v=='x') {
                    int high=digit(look(index_)),low=digit(look(index_+1));
                    if (high<0 || low<0) fail("expected two hex digits");
                    v=16*high+low;
                    index_+=2;
                }
                else if (v!='"' && v!='\'' && v!='\\') fail("unknown escape");
            }
            quoted[num++]=v;
        }
        index_++;
        if (c=='\'') {
            if (num!=1) fail("expected one byte");
            num=quoted[0];
            token=NUMBER;
        } else token=STRING;
        return;
    }
    if (alpha(c)) {
        while (index_<end_ && (alpha(source[index_]) || (source[index_]>='0' && source[index_]<='9'))) index_++;
        token=ID;
        return;
    }
    if (c>='0' && c<='9') {
        int base=10;
        if (c=='0' && (look(index_)=='x' || look(index_)=='b'))
            base=look(index_++)=='x'?16:2;
        else index_--;
        uint64_t value=0;
        for (;;) {
            int d=digit(look(index_));
            if (d<0 || d>=base) fail("invalid integer literal");
            value=value*base+d;
            if (value>UINT32_MAX) fail("integer outside u32");
            index_++;
            if (look(index_)=='_') index_++; // Require a digit on the next iteration.
            else if (digit(look(index_))<0) break;
        }
        if (alpha(look(index_))) fail("invalid integer literal");
        token=NUMBER;num=value;
        return;
    }
    char n=look(index_);
    if (n=='=' && (c=='=' || c=='!' || c=='<' || c=='>')) {
        token=c=='='?EQ:c=='!'?NE:c=='<'?LE:GE;
        index_++;
    } else if (n==c && (c=='<' || c=='>')) {
        token=c=='<'?SHL:SHR;index_++;
    } else if (n==c && (c=='&' || c=='|' || c=='.')) {
        token=c=='&'?AND:c=='|'?OR:RANGE;index_++;
    } else if (c=='-' && n=='>') {token=ARROW;index_++;}
    else if (c=='=' && n=='>') {token=FAT_ARROW;index_++;}
    else token=(uint8_t)c;
}
static int word(const char *s) {
    if (token!=ID) return 0;
    for (unsigned i=start;i<index_;i++) if (!*s || *s++!=source[i]) return 0;
    return !*s;
}
static int keyword(const char *s) {
    if (!word(s)) return 0;
    lex();return 1;
}
static int take(unsigned t) {
    if (token!=t) return 0;
    lex();return 1;
}
static void need(unsigned t) {
    if (take(t)) return;
    if (t==';') fail("expected semicolon");
    if (t==')') fail("expected closing parenthesis");
    if (t==']') fail("expected closing bracket");
    if (t=='=') fail("expected assignment");
    if (t==':') fail("expected type annotation");
    fail("unexpected token or missing punctuation");
}
static Word name(void) {
    if (token!=ID || word("let") || word("for") || word("in") || word("if") || word("while") || word("return") ||
        word("else") || word("true") || word("false") || word("fn") || word("u32") ||
        word("bool") || word("buf") || word("read") || word("write")) fail("expected identifier");
    Word w={start,index_-start};
    lex();return w;
}
static int equal(Word a,Word b) {
    if (a.len!=b.len) return 0;
    for (unsigned i=0;i<a.len;i++) if (source[a.start+i]!=source[b.start+i]) return 0;
    return 1;
}
static int named(Word w,const char *s) {
    for (unsigned i=0;i<w.len;i++) if (!s[i] || source[w.start+i]!=s[i]) return 0;
    return !s[w.len];
}
static int find(Word w) {
    for (unsigned j=0;j<locals;j++) if (equal(vars[j].name,w)) return (int)j;
    return -1;
}
static Function *lookup(Word w) {
    for (unsigned j=0;j<count;j++) if (equal(functions[j].name,w)) return &functions[j];
    return 0;
}
static void nest(void) {if (++depth>MAX_NESTING) fail("nesting limit");}
#include "nex_x86.h"
typedef struct {Word name;Operand value;} Constant;
static Constant constants[64];
static unsigned nconstants,defining;
static Constant *symbol(Word w) {
    for (unsigned i=0;i<nconstants;i++) if (equal(constants[i].name,w)) return &constants[i];
    return 0;
}
static Operand typed(Type t);
#include "nex_records.h"
static Type type(void) {
    if (keyword("u32")) return INTEGER;
    if (keyword("i32")) return I32;
    if (keyword("bool")) return BOOLEAN;
    if (keyword("buf")) return BUFFER;
    if (word("u8")) fail("u8 only in fields");
    if (word("i8")) fail("i8 only in fields");
    if (word("u16")) fail("u16 only in fields");
    if (word("i16")) fail("i16 only in fields");
    if (token==ID) {
        Type t=record_type((Word){start,index_-start});
        if (t>=RECORD) {lex();return t;}
    }
    fail("expected u32, i32, bool or buf");
}
/* Only unannotated number tokens adapt to an i32 context. Other
 * integer values require an explicit conversion when changing sign. */
static int integer(Type t) {return t==INTEGER || t==I32 || t==BARE;}
static int fits(Operand x,Type t) {
    return x.type==t || (x.type==BARE && (t==INTEGER || (t==I32 && x.value<=INT32_MAX)));
}
static Type operands(Operand a,Operand b,unsigned op,unsigned at) {
    int shift=op==SHL || op==SHR;
    Type t=a.type==I32 || (!shift && b.type==I32)?I32:INTEGER;
    if (!fits(a,t) || !fits(b,shift?INTEGER:t))
        fail_at(op=='?'?"choice needs matching integers or two booleans":
                        "binary operands must be u32 or matching i32",at);
    return t;
}
static int64_t signed_value(unsigned x) {
    return x>INT32_MAX?(int64_t)x-0x100000000ll:x;
}
static Operand calculate(unsigned op,Operand a,Operand b,unsigned at) {
    unsigned x=a.value,y=b.value;
    if (op==AND || op==OR) {
        if (a.type!=BOOLEAN || b.type!=BOOLEAN) fail_at("expected bool for logical operator",at);
        return (Operand){BOOLEAN,LITERAL,op==OR?x||y:x&&y};
    }
    Type type=operands(a,b,op,at);
    if ((op=='%' || op=='/') && !y) fail_at("zero divisor in constant",at);
    unsigned value;
    switch (op) {
    case '+':value=x+y;break;
    case '-':value=x-y;break;
    case '*':value=x*y;break;
    case '/':value=type==I32?signed_value(x)/signed_value(y):x/y;break;
    case '%':value=type==I32?signed_value(x)%signed_value(y):x%y;break;
    case '|':value=x|y;break;
    case '^':value=x^y;break;
    case '&':value=x&y;break;
    case SHL:value=x<<(y&31);break;
    case SHR:value=type==I32 && x>INT32_MAX?~((~x)>>(y&31)):x>>(y&31);break;
    default:
        if (type==I32) {x^=0x80000000u;y^=0x80000000u;}
        type=BOOLEAN;
        value=op==EQ?x==y:op==NE?x!=y:op=='<'?x<y:op=='>'?x>y:op==LE?x<=y:x>=y;
        break;
    }
    return (Operand){type,LITERAL,value};
}
static int rank(unsigned op) {
    switch (op) {
    case OR:return 1;
    case AND:return 2;
    case '|':return 3;
    case '^':return 4;
    case '&':return 5;
    case EQ:case NE:return 6;
    case '<':case '>':case LE:case GE:return 7;
    case SHL:case SHR:return 8;
    case '+':case '-':return 9;
    case '*':case '%':case '/':return 10;
    default:return 0;
    }
}
static void expect_type(Type t);
/* The final entry point selects buffer capacity. Link pending checks in
 * their own immediates (previous offset, number of bytes required). */
enum { RECORD_CHECK=0x8000 }; // tag in the low half of a pending limit
static unsigned checks;
static void pending_limit(unsigned size) {
    unsigned at=pos;
    dword((checks<<16)|size);
    checks=at;
}
static void check_access(unsigned size) {
    emit(0x3d); // cmp eax, capacity-size
    pending_limit(size);
    pair(0x76,2);pair(0x0f,0x0b); // jbe +2, ud2
}
static void finish_access(unsigned capacity) {
    unsigned end=pos;
    while (checks) {
        pos=checks;
        unsigned size=output[pos]+256*output[pos+1];
        checks=output[pos+2]+256*output[pos+3];
        unsigned record=size&RECORD_CHECK;
        size&=~RECORD_CHECK;
        if (size>capacity) fail(record?"record exceeds buffer":"string exceeds buffer");
        dword(capacity-size);
    }
    pos=end;
}
static void address(void) {
    need('(');
    expect_type(BUFFER);
    emit(0x50); // push buffer
    need(',');
    expect_type(INTEGER);
}
static Operand load_word(unsigned bytes) {
    if (defining) fail("memory is unavailable in constants");
    address();
    check_access(bytes);
    need(')');
    emit(0x59);
    if (bytes==4) emit(0x8b);
    else pair(0x0f,bytes==2?0xb7:0xb6);
    pair(0x04,0x01); // eax <- [rcx+rax]
    return reg(INTEGER);
}
static void store_word(unsigned bytes) {
    address();
    check_access(bytes);
    emit(0x50);
    need(',');
    expect_type(INTEGER);
    need(')');need(';');
    pair(0x5a,0x59);
    if (bytes==2) emit(0x66);
    pair(bytes==1?0x88:0x89,0x04);emit(0x11); // [rcx+rdx] <- eax, ax or al
}
static void checked_pointer(unsigned reg) {
    // EAX is capacity-length. A past-end zero-length range is valid.
    emit(0x5a);emit(0x58+reg); // pop rdx; pop source or destination
    pair(0x39,0xc2); // cmp edx,eax
    pair(0x76,2);pair(0x0f,0x0b);
    pair(0x01,0xd0+reg); // add esi/edi,edx
}
static void range_args(int copy) {
    address();emit(0x50);need(',');
    if (copy) {
        expect_type(BUFFER);emit(0x50);need(',');
        expect_type(INTEGER);emit(0x50);need(',');
    }
    expect_type(INTEGER);
    pair(0x89,0xc1); // mov ecx,length
    emit(0xb8);pending_limit(0);
    pair(0x29,0xc8); // sub eax,ecx
    pair(0x73,2);pair(0x0f,0x0b); // no unsigned underflow
    if (copy) checked_pointer(6);
    checked_pointer(7);
}
static void byte_range(int copy) {
    range_args(copy);
    if (copy) {
        // Copy backward only if src <= dst < src + len. Interrupt
        // gates clear DF on entry and restore the caller's flags.
        pair(0x89,0xfa);pair(0x29,0xf2); // edx = edi - esi
        pair(0x39,0xca);                  // cmp edx,ecx
        pair(0x73,9);                    // jae rep movsb
        pair(0x8d,0x74);pair(0x0e,0xff); // lea esi,[rsi+rcx-1]
        pair(0x8d,0x7c);pair(0x0f,0xff); // lea edi,[rdi+rcx-1]
        emit(0xfd);                      // std
        pair(0xf3,0xa4);emit(0xfc);      // rep movsb; cld
    } else {
        pair(0x57,0x51); // preserve pointer and length across arbitrary value expressions
        need(',');expect_type(INTEGER);
        pair(0x59,0x5f);
        pair(0xf3,0xaa); // rep stosb
    }
    need(')');need(';');
}
static void put_string(void) {
    address();
    need(',');
    if (token!=STRING) fail("expected quoted literal");
    check_access(num);
    emit(0x5f);pair(0x01,0xc7);   // pop rdi; add edi,eax
    emit(0xb9);dword(num);        // mov ecx,length
    pair(0x01,0xc8);             // next offset
    pair(0x48,0x8d);emit(0x35);dword(7); // lea rsi,[rip+7]
    pair(0xf3,0xa4);             // rep movsb
    emit(0xe9);dword(num);       // skip UTF-8 bytes
    for (unsigned i=0;i<num;i++) emit(quoted[i]);
    lex();
    need(')');
}
static unsigned declare(Word w,Type t,int readonly) {
    if (locals>=SLOTS) fail("limit of 64 local slots");
    if (w.len && (find(w)>=0 || symbol(w) || record_type(w)>=RECORD)) fail_at("duplicate variable",w.start);
    unsigned i=locals++;
    vars[i]=(Variable){w,t,readonly};
    if (locals>peak) peak=locals;
    return i;
}
static Type invoke(Word w) {
    Function *f=lookup(w);
    if (!f) fail_at("unknown function, declare helpers first",w.start);
    functions[count].calls|=1u<<(unsigned)(f-functions);
    /* Save argument values on the stack in source order. Nested calls may
     * use any of our six integer argument registers. */
    for (unsigned i=0;i<f->count;i++) {
        if (i) need(',');
        expect_type(f->args[i]);
        emit(0x50);
    }
    need(')');
    static const uint8_t pop[]={0x5f,0x5e,0x5a,0x59,0x58,0x59};
    for (unsigned i=f->count;i>0;i--) {
        if (i>4) emit(0x41);
        emit(pop[i-1]);
    }
    jump_to(0xe8,f->offset);
    return f->result;
}
static Operand expression(int min_rank);
/* Keys are constant even in a runtime match. A failed comparison leaves
 * EAX intact, so no additional local slot or repeated subject is needed. */
static Operand match_value(void) {
    unsigned labels[16],used=0,done=0,largest=0,selected=0;
    int hit=0;
    Type result=BARE;
    need('(');
    Operand subject=expression(1);
    if (!integer(subject.type)) fail("match needs an integer");
    Type key_type=subject.type==BARE?INTEGER:subject.type;
    need(')');need('{');
    if (!defining) load(subject);
    for (;;) {
        unsigned key=0,branch=0,at=start;
        int fallback=keyword("_");
        if (fallback) {
            if (!used) fail_at("match needs an integer label",at);
        } else {
            if (!token || token=='}') fail("match needs a final _ arm");
            if (used==16) fail("match allows up to 16 labels");
            unsigned fold=defining;
            defining=1;
            Operand label=expression(1);
            defining=fold;
            if (!fits(label,key_type)) fail_at("match label type",at);
            key=label.value;
            for (unsigned i=0;i<used;i++)
                if (labels[i]==key) fail_at("duplicate match label",at);
            labels[used]=key;
            if (!defining) {
                immediate(7,key);
                pair(0x0f,0x85); // jne next label
                branch=hole();
            }
        }
        need(FAT_ARROW);
        at=start;
        Operand value=expression(1);
        if (!integer(value.type) && value.type!=BOOLEAN) fail_at("match arm type",at);
        // Earlier bare numbers still have to fit a later signed arm.
        if (result==BARE) {
            if (value.type==BARE && value.value>largest) largest=value.value;
            if ((used && value.type==BOOLEAN) || (value.type==I32 && largest>INT32_MAX))
                fail_at("match arm type",at);
            result=value.type;
        } else if (!fits(value,result)) fail_at("match arm type",at);
        if (defining) {
            if (!hit && (fallback || key==subject.value)) {selected=value.value;hit=1;}
        } else {
            load(value);
            if (!fallback) {
                chain_jump(&done);
                patch(branch,pos);
            }
        }
        if (fallback) break;
        used++;
        need(',');
    }
    take(',');need('}');
    if (result==BARE) result=INTEGER;
    if (defining) return (Operand){result,LITERAL,selected};
    resolve(done);
    return reg(result);
}
static Operand reference(Word w) {
    Operand x;
    Constant *c=symbol(w);
    Type r=token=='('?record_type(w):BARE;
    if (r>=RECORD) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        address();
        check_access(RECORD_CHECK|records[r-RECORD].size);
        need(')');
        emit(0x59);pair(0x01,0xc8); // pop rcx, add eax,ecx
        x=reg(r);
    } else if (token=='(' && named(w,"match") && !lookup(w)) {
        x=match_value();
    } else if (token=='(' && (named(w,"sizeof") || named(w,"offsetof") || named(w,"countof")) && !lookup(w)) {
        x=layout_value(w);
    } else if (token=='(' && (named(w,"u32") || (named(w,"i32") && !lookup(w)))) {
        lex();x=expression(1);need(')');
        if (!integer(x.type)) fail_at("expected u32 or i32",w.start);
        x.type=named(w,"u32")?INTEGER:I32;
    } else if (token=='(' && named(w,"offer") && !lookup(w)) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        range_args(0);
        need(')');
        pair(0x89,0xce); // mov esi,ecx
        constant(N_OFFER);pair(0xcd,0x80);
        x=reg(BOOLEAN);
    } else if (token=='(' && (named(w,"phrase") || named(w,"inks")) && !lookup(w)) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        int colors=named(w,"inks");
        address();
        check_access(colors?4*INK_COUNT:PHRASE_STEPS);
        need(')');
        emit(0x5f);pair(0x01,0xc7); // pop rdi, add edi,eax
        constant(colors?N_INKS:N_PHRASE);pair(0xcd,0x80);
        x=reg(BOOLEAN);
    } else if (token=='(' && (named(w,"send") || named(w,"recv_or") ||
               named(w,"peer") || named(w,"chime") || named(w,"wait_input")) && !lookup(w)) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        unsigned op=named(w,"send")?N_SEND:named(w,"recv_or")?N_RECV:named(w,"chime")?N_CHIME:
                    named(w,"wait_input")?N_WAIT_INPUT:N_PEER;
        if (op==N_CHIME) instrument=1;
        lex();
        if (op!=N_PEER && op!=N_WAIT_INPUT) {expect_type(INTEGER);pair(0x89,0xc7);}
        need(')');
        constant(op);pair(0xcd,0x80);
        // The raw receive ABI also returns a success bit above the
        // word. Clear it even when this result is used as an address.
        if (op==N_RECV) pair(0x89,0xc0);
        x=reg(op==N_RECV || op==N_PEER?INTEGER:BOOLEAN);
    } else if (token=='(' && (named(w,"read32") || named(w,"read16")) && !lookup(w)) {
        x=load_word(named(w,"read16")?2:4);
    } else if (token=='(' && (named(w,"div_or") || named(w,"rem_or")) && !lookup(w)) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        lex();
        Operand a=expression(1);
        load(a);emit(0x50);need(',');
        Operand b=expression(1);
        load(b);emit(0x50);need(',');
        Operand fallback=expression(1);
        need(')');
        Type t=a.type==I32 || b.type==I32 || fallback.type==I32?I32:INTEGER;
        if (!fits(a,t) || !fits(b,t) || !fits(fallback,t))
            fail_at("division expects three u32 or three i32",w.start);
        load(fallback);
        dynamic_division(named(w,"div_or")?'/':'%',t);
        x=reg(t);
    } else if (token=='(' && named(w,"put") && !lookup(w)) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        put_string();
        x=reg(INTEGER);
    } else if (take('(')) {
        if (defining) fail_at("function calls are unavailable in constants",w.start);
        x=reg(invoke(w));
    } else if (c) x=c->value;
    else if (defining) fail_at("unknown constant",w.start);
    else {
        int slot=find(w);
        if (slot<0) fail_at("unknown variable",w.start);
        x=(Operand){vars[slot].type,LOCAL,slot};
    }
    return x;
}
static Operand expression(int min_rank) {
    nest();
    Operand x;
    if (take('(')) {x=expression(1);need(')');}
    else if (token==NUMBER) {x=(Operand){BARE,LITERAL,num};lex();}
    else if (keyword("read")) x=load_word(1);
    else if (word("true") || word("false")) {
        x=(Operand){BOOLEAN,LITERAL,word("true")};
        lex();
    } else if (token=='!' || token=='~' || token=='-') {
        unsigned at=start;
        int invert=token=='!',negative=token=='-';
        lex();
        x=expression(11);
        if (invert && x.type!=BOOLEAN) fail("expected bool after !");
        if (negative) {
            if (x.type==BARE && x.value>0x80000000u) fail_at("negative integer out of range",at);
            if (x.type!=BARE && x.type!=I32) fail_at("expected i32",at);
            x.type=I32;
        } else if (!invert && !integer(x.type)) fail_at("expected u32 or i32 after ~",at);
        if (x.type==BARE) x.type=INTEGER;
        if (negative && x.form==LITERAL) x.value=0-x.value;
        else if (defining) x.value=invert?!x.value:~x.value;
        else if (invert && x.form==FLAGS) x.value^=1;
        else {
            load(x);
            if (invert) {pair(0x83,0xf0);emit(1);}
            else pair(0xf7,negative?0xd8:0xd0);
            x=reg(x.type);
        }
    } else {
        Word w;
        if (word("u32")) {w=(Word){start,3};lex();if (token!='(') fail_at("expected identifier",w.start);}
        else w=name();
        x=reference(w);
    }
    if (take('.')) x=load_field(x);
    while (rank(token)>=min_rank) {
        unsigned op=token,operator_start=start;
        lex();
        if (defining) {
            Operand right=expression(rank(op)+1);
            x=calculate(op,x,right,operator_start);
            continue;
        }
        load(x);
        if (op==AND || op==OR) {
            if (x.type!=BOOLEAN) fail("expected bool for logical operator");
            pair(0x85,0xc0);
            pair(0x0f,op==AND?0x84:0x85);
            unsigned done=hole();
            Operand right=expression(rank(op)+1);
            if (right.type!=BOOLEAN) fail("expected bool for logical operator");
            load(right);
            patch(done,pos);
            x=reg(BOOLEAN);
            continue;
        }
        emit(0x50);
        Operand right=expression(rank(op)+1);
        Type t=operands(x,right,op,operator_start);
        if ((op=='%' || op=='/') && (right.form!=LITERAL || !right.value))
            fail_at("divisor must be a nonzero literal",operator_start);
        x=binary(op,right,t);
    }
    if (min_rank==1 && token=='?') {
        unsigned at=start,branch=0,done=0;
        if (x.type!=BOOLEAN) fail("expected bool before ?");
        if (!defining) branch=false_branch(x);
        lex();
        Operand yes=expression(1);
        need(':');
        if (!defining) {
            load(yes);
            emit(0xe9);
            done=hole();
            patch(branch,pos);
        }
        Operand no=expression(1);
        Type t=yes.type==BOOLEAN && no.type==BOOLEAN?BOOLEAN:operands(yes,no,'?',at);
        if (defining) x=(Operand){t,LITERAL,x.value?yes.value:no.value};
        else {
            load(no);
            patch(done,pos);
            x=reg(t);
        }
    }
    depth--;
    return x;
}
static Operand typed(Type t) {
    unsigned at=start;
    Operand x=expression(1);
    if (!fits(x,t)) fail_at(t==BOOLEAN?"expected bool":t==BUFFER?"expected buf":
                            t==I32?"expected i32":t>=RECORD?"expected matching record":"expected u32",at);
    x.type=t;
    return x;
}
static void expect_type(Type t) {load(typed(t));}
static void definition(void) {
    if (nconstants>=sizeof(constants)/sizeof(*constants)) fail("limit of 64 constants");
    Word w=name();
    if (symbol(w) || lookup(w) || record_type(w)>=RECORD) fail_at("duplicate constant",w.start);
    need(':');
    Type t=type();
    if (t==BUFFER) fail("constants cannot have type buf");
    if (t>=RECORD) fail("constants cannot hold records");
    need('=');
    defining=1;
    Operand value=typed(t);
    defining=0;
    need(';');
    constants[nconstants++]=(Constant){w,value};
}
static int block(void);
typedef struct {unsigned breaks,continues;} Loop;
static Loop *active;
static void loop_body(unsigned head,unsigned done,int index) {
    Loop loop={0},*outer=active;
    active=&loop;
    block();
    active=outer;
    resolve(loop.continues);
    if (index>=0) local(0xff,0,index);
    jump_to(0xe9,head);
    resolve(loop.breaks);
    patch(done,pos);
}
static void conditional(void) {
    unsigned branch=false_branch(typed(BOOLEAN));
    block();
    if (keyword("else")) {
        emit(0xe9);
        unsigned done=hole();
        patch(branch,pos);
        if (keyword("if")) {nest();conditional();depth--;}
        else block();
        branch=done;
    }
    patch(branch,pos);
}
static void range(void) {
    unsigned base=locals;
    Word w=name();
    if (!keyword("in")) fail("expected in after for index");
    unsigned at=start;
    Operand from=expression(1);
    if (!integer(from.type)) fail_at("expected u32 or i32",at);
    load(from);
    need(RANGE);
    unsigned index=declare((Word){0},INTEGER,1);
    store_slot(index);
    Operand until=expression(1);
    Type t=operands(from,until,RANGE,at);
    vars[index].type=t;
    load(until);
    unsigned limit=declare((Word){0},t,1);
    store_slot(limit);
    if (find(w)>=0 || symbol(w)) fail_at("duplicate variable",w.start);
    vars[index].name=w;
    unsigned head=pos;
    read_slot(index);
    local(0x3b,0,limit); // cmp eax, [rbp-offset]
    pair(0x0f,t==I32?0x8d:0x83); // jge or jae
    loop_body(head,hole(),index);
    locals=base;
}
static int block(void) {
    nest();
    unsigned base=locals;
    int returned=0;
    need('{');
    while (!take('}')) {
        if (returned) fail("unreachable statement");
        if (keyword("for")) range();
        else if (keyword("write")) store_word(1);
        else if (keyword("return")) {
            expect_type(functions[count].result);
            need(';');
            pair(0xc9,0xc3); // leave; ret
            returned=1;
        } else if (keyword("while")) {
            unsigned head=pos;
            unsigned branch=false_branch(typed(BOOLEAN));
            loop_body(head,branch,-1);
        } else if (keyword("if")) conditional();
        else {
            int decl=keyword("let");
            Word w=name();
            if (!decl && token=='(' && (named(w,"copy") || named(w,"fill"))) {
                byte_range(named(w,"copy"));
                continue;
            }
            if (!decl && named(w,"write32") && token=='(') {store_word(4);continue;}
            if (!decl && named(w,"write16") && token=='(') {store_word(2);continue;}
            if (!decl && token=='(') {
                if (!lookup(w) && (record_type(w)>=RECORD || named(w,"i32") ||
                    named(w,"div_or") || named(w,"rem_or") || named(w,"read16") ||
                    named(w,"read32") || named(w,"sizeof") || named(w,"offsetof") || named(w,"countof")))
                    fail_at("expected a function call",w.start);
                reference(w);  // the callee has run, EAX is no longer needed
                need(';');
                continue;
            }
            if (!decl && token==';' && (named(w,"break") || named(w,"continue"))) {
                if (!active) fail_at("expected enclosing loop",w.start);
                chain_jump(named(w,"break")?&active->breaks:&active->continues);
                lex();
                returned=1;
                continue;
            }
            int slot=find(w);
            if (decl) {
                if (slot>=0 || locals==SLOTS) fail_at("duplicate name or 64 variables",w.start);
                need(':');
                Type v=type();need('=');expect_type(v);
                slot=declare(w,v,0);
            } else {
                if (symbol(w)) fail_at("constant is read-only",w.start);
                if (slot<0) fail_at("unknown assignment target",w.start);
                if (vars[slot].readonly) fail_at("loop index is read-only",w.start);
                if (take('.')) {
                    store_field(slot);
                    continue;
                }
                need('=');expect_type(vars[slot].type);
            }
            need(';');
            store_slot(slot);
        }
    }
    locals=base;depth--;
    return returned;
}
static void function(void) {
    unsigned begin=start;
    if (word("use")) fail("imports must precede declarations");
    if (word("const")) fail("declare constants before functions");
    if (word("struct")) fail("declare records before functions");
    if (!keyword("fn")) fail("expected fn");
    if (count>=FUNCTIONS) fail("limit of 32 functions");
    Function *f=functions+count;
    f->begin=begin;
    f->end=end_;
    f->constants=nconstants;
    f->records=nrecords;
    f->name=name();
    if (lookup(f->name) || symbol(f->name) || record_type(f->name)>=RECORD)
        fail_at("duplicate function",f->name.start);
    locals=peak=0;
    need('(');
    if (!take(')')) {
        do {
            if (locals>=ARGS) fail("limit of 6 parameters");
            Word arg=name();need(':');
            Type t=type();
            f->args[locals]=t;
            declare(arg,t,0);
        } while (take(','));
        need(')');
    }
    f->count=locals;
    need(ARROW);
    f->result=type();
    f->offset=pos;
    emit(0x55);emit(0x48);pair(0x89,0xe5);
    emit(0x48);pair(0x81,0xec);
    unsigned frame=hole();
    static const uint8_t store[]={0x7d,0x75,0x55,0x4d,0x45,0x4d};
    for (unsigned i=0;i<f->count;i++) {
        if (i>=4) emit(0x44);
        pair(0x89,store[i]);emit(-4*(i+1));
    }
    if (!block()) fail("function requires final return");
    unsigned end=pos;
    pos=frame;dword((peak*4+15)&~15u);pos=end;
    count++; // only complete functions can be called
}
extern const uint8_t raster_entry[],raster_end[],score_entry[],score_end[];
extern const uint8_t live_entry[],live_end[],live_update_rel[];
extern const uint8_t filter_entry[],filter_end[],draw_entry[],draw_end[];
static void wrapper(const uint8_t *start,const uint8_t *end,unsigned dest) {
    unsigned length=(uintptr_t)end-(uintptr_t)start;
    for (unsigned i=0;i<length;i++) emit(start[i]);
    jump_to(0xe9,dest);
}
static int live_args(const Function *f) {
    if (f->result!=INTEGER || f->args[0]!=BUFFER) return 0;
    for (unsigned i=1;i<f->count;i++) if (f->args[i]!=INTEGER) return 0;
    return 1;
}
static void live_wrapper(const Function *paint) {
    const Function *update=0;
    for (unsigned i=0;i<count-1;i++)
        if (named(functions[i].name,"update")) update=&functions[i];
    if (paint->count!=4 || !live_args(paint)) fail("expected paint(buf,x,y,t) -> u32");
    if (!update || update->count<3 || update->count>6 || !live_args(update))
        fail("expected update(buf,keys,t[,seed[,held[,music]]]) -> u32");
    unsigned position=pos+((uintptr_t)live_update_rel-(uintptr_t)live_entry);
    wrapper(live_entry,live_end,paint->offset);
    patch(position,update->offset);
}
#include "nex_modules.h"
static void image(unsigned length) {
    pos=sizeof(Elf)+2*sizeof(Segment);
    unit(0,length);
    if (loaded) link_project();
    const Function *f=&functions[count-1];

    int draw=named(f->name,"draw") && (f->count>1 || f->args[0]==BUFFER);
    int live=draw || (named(f->name,"paint") && (f->count>1 || f->args[0]==BUFFER));
    int filter=named(f->name,"filter") && (f->count>1 || f->args[0]==BUFFER);
    int pixel=named(f->name,"pixel");
    int scalar=!pixel && !live && !filter && !named(f->name,"score");
    if (f->result!=INTEGER && !(scalar && f->result==I32)) fail("entry must return u32 or scalar i32");
    unsigned memory=live?STATE_ADDR+STATE_SIZE-FRAME_ADDR:pixel?FRAME_SIZE:0;
    finish_access(draw?memory:filter?DOCUMENT_SIZE:STATE_SIZE);
    if (!live && !filter) for (unsigned i=0;i<f->count;i++)
        if (f->args[i]!=INTEGER && !(scalar && f->args[i]==I32))
            fail("entry parameters must be u32 or scalar i32");
    unsigned entry=pos;
    if (live && instrument) {emit(0xba);dword(WINDOW_INSTRUMENT);} // RDX hint for N_WINDOW
    if (draw) {
        if (f->count<3 || f->count>6 || !live_args(f))
            fail("expected draw(buf,keys,t[,seed[,held[,music]]]) -> u32");
        wrapper(draw_entry,draw_end,f->offset);
    }
    else if (live) live_wrapper(f);
    else if (filter) {
        if (f->count<3 || f->count>4 || f->args[0]!=BUFFER ||
            f->args[1]!=INTEGER || f->args[2]!=BUFFER ||
            (f->count==4 && f->args[3]!=INTEGER))
            fail("expected filter(buf,len,buf[,arg]) -> u32");
        memory=2*DOCUMENT_SIZE;
        wrapper(filter_entry,filter_end,f->offset);
    }
    else if (pixel) {
        if (f->count<2 || f->count>3) fail("expected pixel(x,y[,n])");
        wrapper(raster_entry,raster_end,f->offset);
    } else if (named(f->name,"score")) {
        if (f->count<1 || f->count>2) fail("expected score(t[,n])");
        wrapper(score_entry,score_end,f->offset);
    } else {
        if (f->count>1) fail("expected scalar([n])");
        jump_to(0xe8,f->offset);
        pair(0x89,0xc7);
        constant(f->result==I32?N_SIGNED:N_RESULT);pair(0xcd,0x80);
        pair(0x31,0xff);constant(N_EXIT);pair(0xcd,0x80);
        pair(0x0f,0x0b);
    }
    Elf e={.ident={127,'E','L','F',2,1,1,'N'},.type=2,.machine=62,.version=1,
           .entry=USER_BASE+entry,.phoff=sizeof(Elf),
           .ehsize=sizeof(Elf),.phentsize=sizeof(Segment),.phnum=memory?2:1};
    Segment p={.type=1,.flags=5,.vaddr=USER_BASE,.paddr=USER_BASE,
               .filesz=pos,.memsz=pos,.align=4096};
    if (memory) {
        Segment frame={.type=1,.flags=6,.vaddr=FRAME_ADDR,.paddr=FRAME_ADDR,
                       .memsz=memory,.align=4096};
        for (unsigned i=0;i<sizeof(frame);i++) output[sizeof(e)+sizeof(p)+i]=((uint8_t *)&frame)[i];
    }
    for (unsigned i=0;i<sizeof(e);i++) output[i]=((uint8_t *)&e)[i];
    for (unsigned i=0;i<sizeof(p);i++) output[sizeof(e)+i]=((uint8_t *)&p)[i];
}
int main(unsigned unused) {
    (void)unused;
    uint64_t len=call(N_INPUT,(uintptr_t)source,LIMIT,0);
    if (len>LIMIT) {say("use build FILE [argument]");return 1;}
    image(len);
    if (call(N_PUBLISH,(uintptr_t)output,pos,0)) {say("NEXC cannot publish ELF");return 1;}
    return 0;
}
