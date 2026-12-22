#include "../src/hle/sonic_ui.h"
#include "../src/sonic_stream.h"
#include <cassert>
#include <fstream>
#include <vector>
#include <cstdio>

static std::vector<uint8_t> read(const char* path) {
    std::ifstream f(path, std::ios::binary);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}

int main(int argc, char** argv) {
    // Literal, overlapping distance-3 repeat, distance-1 repeat, incomplete token.
    const uint8_t input[] = {3,'a','b','c',0x46,3,0x43,1,0x80,0x80,0x80,0x80,1,2,3,4};
    uint8_t dst[32]{};
    unsigned n;
    assert(sonic_stream_tokens(input,sizeof input,dst,sizeof dst,0,&n)==8);
    assert(n==18 && !memcmp(dst,"abcabcabcabccccccc",18));
    for (unsigned len=0;len<8;++len)
        assert(!sonic_stream_tokens(input,len,dst,sizeof dst,0,&n) && !n);
    assert(!sonic_stream_tokens(input+4,sizeof input-4,dst,sizeof dst,0,&n) && !n);
    assert(!sonic_stream_tokens(input,sizeof input,dst,2,0,&n) && !n);

    // Optional real game fixtures: compressed first entry and decoded BCSV pairs.
    assert(argc%2 == 1);
    for (int i=1;i<argc;i+=2) {
        auto src = read(argv[i]), text = read(argv[i+1]);
        std::vector<uint8_t> output(text.size());
        unsigned pos = 21 + strlen((char*)src.data()+20), done=0;
        while (done < output.size()) {
            unsigned used = sonic_stream_tokens(src.data()+pos,src.size()-pos,
                output.data()+done,output.size()-done,done,&n);
            assert(used && n);
            pos += used;
            done += n;
        }
        assert(output == text);
        assert(sonic_ui::tutorials(output.data(),output.size()) == 3);
        assert(!sonic_ui::tutorials(output.data(),output.size()));
        std::printf("%s: %u bytes, 3 hints OK\n",argv[i+1],done);
    }
}
