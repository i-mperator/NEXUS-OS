#include "api.h"
int main(unsigned n) {
    if (n==4 || n==5) {
        char data[64];
        if (call(N_OUTPUT,(uintptr_t)data,1,0)!=UINT64_MAX) return 1;
        if (n==4) {
            if (call(N_DOCUMENT,(uintptr_t)data,sizeof(data),0)!=UINT64_MAX) return 1;
            say("document requires a grant");
            return 0;
        }
        if (call(N_DOCUMENT,0,sizeof(data),0)!=UINT64_MAX) return 1;
        uint64_t len=call(N_DOCUMENT,(uintptr_t)data,sizeof(data),0);
        if (len>sizeof(data) || call(N_DOCUMENT,(uintptr_t)data,sizeof(data),0)!=UINT64_MAX) return 1;
        say("document snapshot ready");
        sleep_ticks(70);
        if (call(N_OUTPUT,(uintptr_t)data,len,0)) return 1;
        if (call(N_OUTPUT,(uintptr_t)data,len,0)!=UINT64_MAX) return 1;
        say("document grant consumed");
        return 0;
    }
    if (n==3) {
        const char message[]="unknown variable";
        const char path[]="\"part.nex\"";
        if (call(N_INPUT,MODULE_BASE,MODULE_BYTES,0)!=UINT64_MAX ||
            call(N_MODULE,(uintptr_t)(path+1),8,1)!=UINT64_MAX) return 1;
        if (call(N_DIAG,(uintptr_t)message,sizeof(message)-1,0)!=UINT64_MAX) return 1;
        say("diagnostic requires compiler");
        return 0;
    }
    if (n==1) {
        if (call(N_WRITE,0,20,0)!=UINT64_MAX) return 1;
        say("bad pointer rejected");
        return 0;
    }
    if (n==2) {
        if (call(N_WINDOW,0,0,0) || !call(N_WINDOW,0,0,0)) return 1;
        if (!call(N_PRESENT,0,VIEW_BYTES,0) ||
            !call(N_PRESENT,USER_END-4096,VIEW_BYTES,0) ||
            !call(N_PRESENT,USER_BASE,1,0)) return 1;
        say("surface bounds rejected");
    }
    say("testing invalid instruction");
    __asm__ volatile("ud2");
    return 1;
}
