// The sound pieces come from the sound tests' own builders (tests/audio/sound_tests.cpp), included with its main renamed.
#define main sound_tests_main
#include "../audio/sound_tests.cpp"
#undef main

#include "maker.h"

void make_sound(Blob* csar, Blob* stream) {
    Rig r;
    *csar = r.csar;
    StreamSpec s;
    s.enc = 1; s.loop = true; s.rate = 32728; s.ls = 160; s.samples = 480;
    s.block_size = 960; s.block_samples = 480; s.last_size = 960; s.last_samples = 480; s.last_padded = 960;
    Bytes l, rr;
    for (int i = 0; i < 480; i++) { l.push_back(8000 & 0xFF); l.push_back(8000 >> 8); rr.push_back((uint8_t)(-4000 & 0xFF)); rr.push_back((uint8_t)((-4000 >> 8) & 0xFF)); }
    s.blocks.push_back({l, rr});
    s.ch.resize(2);
    *stream = make_cstm(s);
}
