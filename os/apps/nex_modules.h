/* Keep Word offsets relative to the whole read-only arena. Restoring
 * only the parent cursor after a use leaves its next token unread. */
static int module_name(Word w) {
    const char *s=source+w.start;
    unsigned first=s[0]=='@';
    if (w.len<first+5 || w.len>23 || s[first]=='.' ||
        !named((Word){w.start+w.len-4,4},".nex")) return 0;
    for (unsigned i=first;i<w.len;i++)
        if (!alpha(s[i]) && (s[i]<'0' || s[i]>'9') && s[i]!='-' && s[i]!='.') return 0;
    return 1;
}
static void unit(unsigned slot,unsigned length) {
    index_=slot*MODULE_STRIDE;
    unsigned end=index_+length;
    end_=end;
    for (unsigned i=index_;i<end;i++)
        if (!source[i]) fail_at("unexpected null byte",i);
    lex();
    while (keyword("use")) {
        if (token!=STRING) fail("expected a module in double quotes");
        Word w={start+1,num};
        if (index_-start!=w.len+2 || !module_name(w))
            fail_at("expected a simple .nex module name",w.start);
        if (slot && source[modules[slot-1].start]=='@' && source[w.start]!='@')
            fail_at("library imports must start with @",w.start);
        lex();
        if (token!=';') fail("expected semicolon");
        unsigned resume=index_,i=0;
        while (i<loaded && !equal(modules[i],w)) i++;
        if (i<loaded) {
            if (!(joined&(1u<<(i+1)))) fail_at("module cycle",w.start);
        } else {
            if (loaded==MODULE_LIMIT) fail_at("limit of 8 modules",w.start);
            uint64_t n=call(N_MODULE,(uintptr_t)(source+w.start),w.len,loaded+1);
            if (n==UINT64_MAX-1) fail_at("module cycle",w.start);
            if (n==UINT64_MAX-2) fail_at("library imports must start with @",w.start);
            if (n==UINT64_MAX-3) fail_at("module has unsaved edits",w.start);
            if (n>MODULE_BYTES) fail_at("module unavailable",w.start);
            modules[loaded++]=w;
            unit(loaded,n);
        }
        index_=resume;
        end_=end;
        lex();
    }
    unsigned before=count;
    locals=0;
    while (word("const") || word("struct")) {
        if (keyword("const")) definition();
        else {lex();record_definition();}
    }
    while (token) {
        /* Checking a library should not require space for its combined
         * machine code. Reuse the ELF buffer for one body at a time. */
        if (loaded) {pos=sizeof(Elf)+2*sizeof(Segment);checks=instrument=0;}
        function();
    }
    if (!slot && count==before) fail("expected fn");
    joined|=1u<<slot;
}

/* A function can only call a previous declaration. A reverse pass gives
 * the exact closure. Replay these functions in their original declaration
 * environments so calls, bounds checks and instrument hints all refer to
 * the retained code. No second read or copy of source files is needed. */
static void link_project(void) {
    unsigned n=count,needed=1u<<(count-1),eof=start;
    if (named(functions[n-1].name,"paint"))
        for (unsigned i=0;i<n;i++) if (named(functions[i].name,"update")) needed|=1u<<i;
    for (unsigned i=n;i>0;i--)
        if (needed&(1u<<(i-1))) needed|=functions[i-1].calls;
    pos=sizeof(Elf)+2*sizeof(Segment);
    checks=instrument=0;
    for (unsigned i=0;i<n;i++) if (needed&(1u<<i)) {
        Function *f=functions+i;
        count=i;
        nconstants=f->constants;
        nrecords=f->records;
        index_=f->begin;
        end_=f->end;
        lex();
        function();
    }
    start=eof;
}
