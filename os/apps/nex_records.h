#pragma once
/* Packed views have no runtime descriptors. A record type is a nominal
 * index into this compiler task's tables. Its value is a checked address. */
typedef struct {Word name;unsigned first,count,size;} Record;
typedef struct {Word name;Type type;unsigned offset,bytes;} Member;
static Record records[16];
static Member fields[128];
static unsigned nrecords,nfields;

static Type record_type(Word w) {
    for (unsigned i=0;i<nrecords;i++)
        if (equal(records[i].name,w)) return (Type)(RECORD+i);
    return BARE;
}
static const Member *member(Type t) {
    if (t<RECORD || (unsigned)t-RECORD>=nrecords) fail("expected record");
    const Record *r=&records[t-RECORD];
    Word w=name();
    for (unsigned i=0;i<r->count;i++) {
        const Member *m=fields+r->first+i;
        if (equal(m->name,w)) return m;
    }
    fail_at("unknown field",w.start);
}
static void record_definition(void) {
    if (nrecords>=sizeof(records)/sizeof(*records)) fail("limit of 16 records");
    Word w=name();
    if (record_type(w)>=RECORD || symbol(w) || lookup(w) || named(w,"u8") || named(w,"i32") ||
        named(w,"i8") || named(w,"u16") || named(w,"i16") ||
        named(w,"sizeof") || named(w,"offsetof")) fail_at("duplicate or reserved record name",w.start);
    Record *r=records+nrecords;
    *r=(Record){.name=w,.first=nfields};
    need('{');
    do {
        if (nfields>=sizeof(fields)/sizeof(*fields)) fail("limit of 128 fields");
        Word key=name();
        for (unsigned i=r->first;i<nfields;i++)
            if (equal(fields[i].name,key)) fail_at("duplicate field",key.start);
        need(':');
        Type t;
        unsigned width=4;
        if (keyword("i32")) t=I32;
        else if (keyword("u32")) t=INTEGER;
        else if (keyword("bool")) {t=BOOLEAN;width=1;}
        else if (keyword("u8")) {t=INTEGER;width=1;}
        else if (keyword("i8")) {t=I32;width=1;}
        else if (keyword("u16")) {t=INTEGER;width=2;}
        else if (keyword("i16")) {t=I32;width=2;}
        else fail("expected integer or bool field");
        fields[nfields++]=(Member){key,t,r->size,width};
        r->count++;
        r->size+=width;
    } while (take(',') && token!='}');
    need('}');
    nrecords++;
}
static Operand layout_value(int offset) {
    need('(');
    Word w=name();
    Type t=record_type(w);
    if (t<RECORD) fail_at("unknown record",w.start);
    unsigned n=records[t-RECORD].size;
    if (offset) {need(',');n=member(t)->offset;}
    need(')');
    return (Operand){INTEGER,LITERAL,n};
}

/* The base in rax or rcx was checked for the entire record at binding.
 * Statically known fields need only a ModRM byte and displacement. */
static void displacement(unsigned modrm,unsigned offset) {
    if (!offset) emit(modrm);
    else if (offset<128) pair(0x40|modrm,offset);
    else {emit(0x80|modrm);dword(offset);}
}
static Operand load_field(Operand base) {
    const Member *m=member(base.type);
    load(base);
    if (m->type==BOOLEAN) {
        emit(0x80);displacement(0x38,m->offset);emit(0); // cmp byte [rax+offset],0
        return (Operand){BOOLEAN,FLAGS,5};
    }
    if (m->bytes<4) pair(0x0f,(m->type==I32?0xbe:0xb6)+(m->bytes==2));
    else emit(0x8b);
    displacement(0,m->offset);
    return reg(m->type);
}
static void store_field(unsigned slot,const Member *m) {
    // The local binding cannot be reassigned by the right-hand expression.
    local(0x8b,1,slot); // ecx <- view
    if (m->bytes==2) emit(0x66);
    emit(m->bytes==1?0x88:0x89);
    displacement(1,m->offset); // [rcx+offset] <- al, ax or eax
}
