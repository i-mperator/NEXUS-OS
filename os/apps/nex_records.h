#pragma once
/* Packed views have no runtime descriptors. A record type is a nominal
 * index into this compiler task's tables. Its value is a checked address. */
typedef struct {Word name;unsigned first,count,size;} Record;
typedef struct {Word name;Type type;unsigned offset,bytes,count;} Member;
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
        int array=take('[');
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
        unsigned length=0;
        if (array) {
            need(';');
            unsigned at=start;
            defining=1;
            length=typed(INTEGER).value;
            defining=0;
            if (!length) fail_at("array length must be positive",at);
            need(']');
        }
        // Check before multiplying, even for a length of UINT32_MAX.
        unsigned elements=array?length:1;
        if (elements>(20480-r->size)/width) fail_at("record exceeds 20480 bytes",key.start);
        fields[nfields++]=(Member){key,t,r->size,width,length};
        r->count++;
        r->size+=width*elements;
    } while (take(',') && token!='}');
    need('}');
    nrecords++;
}
static Operand layout_value(Word op) {
    need('(');
    Word w=name();
    Type t=record_type(w);
    if (t<RECORD) fail_at("unknown record",w.start);
    unsigned n=records[t-RECORD].size;
    if (!named(op,"sizeof")) {
        need(',');
        unsigned at=start;
        const Member *m=member(t);
        if (named(op,"countof")) {
            if (!m->count) fail_at("expected array field",at);
            n=m->count;
        } else n=m->offset;
    }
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
/* EAX holds a checked record base. A literal index folds into the
 * displacement. For a computed index keep the base across nested calls,
 * check the unsigned index, then form base + index * width in EAX. */
static unsigned element_offset(const Member *m) {
    if (!m->count) {
        if (token=='[') fail("expected array field");
        return m->offset;
    }
    if (!take('[')) fail("array field needs an index");
    emit(0x50);
    unsigned at=start;
    Operand index=typed(INTEGER);
    need(']');
    if (index.form==LITERAL) {
        if (index.value>=m->count) fail_at("array index out of bounds",at);
        pos--; // a deferred literal emitted nothing after the push
        return m->offset+index.value*m->bytes;
    }
    load(index);
    immediate(7,m->count);
    pair(0x72,2);pair(0x0f,0x0b); // jb +2, ud2
    emit(0x59);
    pair(0x8d,0x04);emit(m->bytes==4?0x81:m->bytes==2?0x41:0x01); // lea eax,[rcx+rax*scale]
    return m->offset;
}
static Operand load_field(Operand base) {
    const Member *m=member(base.type);
    load(base);
    unsigned offset=element_offset(m);
    if (m->type==BOOLEAN) {
        emit(0x80);displacement(0x38,offset);emit(0); // cmp byte [rax+offset],0
        return (Operand){BOOLEAN,FLAGS,5};
    }
    if (m->bytes<4) pair(0x0f,(m->type==I32?0xbe:0xb6)+(m->bytes==2));
    else emit(0x8b);
    displacement(0,offset);
    return reg(m->type);
}
static void store_field(unsigned slot) {
    const Member *m=member(vars[slot].type);
    unsigned offset=m->offset;
    if (m->count) {
        read_slot(slot);
        offset=element_offset(m);
        emit(0x50); // preserve the checked destination before evaluating the value
    } else if (token=='[') fail("expected array field");
    need('=');
    load(typed(m->type));
    need(';');
    if (m->count) emit(0x59);
    else local(0x8b,1,slot); // ecx <- view
    if (m->bytes==2) emit(0x66);
    emit(m->bytes==1?0x88:0x89);
    displacement(1,offset); // [rcx+offset] <- al, ax or eax
}
