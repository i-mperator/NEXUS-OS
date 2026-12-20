#include "sky.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

// The encoder verifies every pixel with the exact decoder used in the kernel.
static void pack(const char *file) {
    std::vector<uint32_t> raw(1024*768), check(raw.size());
    if (std::fread(raw.data(),4,raw.size(),stdin)!=raw.size()) std::abort();
    std::vector<uint8_t> data;
    uint32_t last=0;
    for (uint32_t rgb:raw) {
        auto delta=[&](int bit) {return int((rgb>>bit)&255)-int((last>>bit)&255);};
        int g=delta(8),r=delta(16)-g,b=delta(0)-g;
        if (g>=-7 && g<=7 && r>=-2 && r<=1 && b>=-2 && b<=1) {
            data.push_back((g+7)*16+(r+2)*4+b+2);
        } else {
            data.push_back(255);
            for (int i=0;i<24;i+=8) data.push_back(rgb>>i);
        }
        last=rgb;
    }
    if (!unpack_sky(data.data(),data.size(),check.data(),check.size()) || raw!=check ||
        unpack_sky(data.data(),data.size()-1,check.data(),check.size())) std::abort();
    std::FILE *stream=std::fopen(file,"wb");
    if (!stream || std::fwrite(data.data(),1,data.size(),stream)!=data.size() ||
        std::fclose(stream)) std::abort();
}
int main(int argc,char **argv) {
    if (argc!=3) return 1;
    pack(argv[1]);
    pack(argv[2]);
    return std::getchar()==EOF?0:1;
}
