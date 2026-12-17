// The differential tests' side of src/platform/audio/seq_math: each subcommand reads cases from stdin (one per line, numbers in hex
// as bit patterns for floats) and prints what our functions give, for tests/differential/test_seq_math.py to compare with the
// original's code run in Unicorn. The first argument is the subcommand, the second the path of the player's own code.bin (the
// tables come from it).
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/platform/audio/seq_math.h"

using namespace albw_audio;

static float F(uint32_t b) { float f; memcpy(&f, &b, 4); return f; }
static uint32_t B(float f) { uint32_t b; memcpy(&b, &f, 4); return b; }

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc < 2) return 2;
    const std::string cmd = argv[1];
    SoundTables tables;
    if (argc > 2) {
        std::ifstream in(argv[2], std::ios::binary);
        std::vector<uint8_t> code((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (!SoundTables::from_game_code(code.data(), code.size(), &tables)) { fprintf(stderr, "no tables\n"); return 3; }
    }
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        unsigned long long v[64] = {};
        int n = 0;
        for (char* p = strtok(line, " \n"); p && n < 64; p = strtok(nullptr, " \n")) v[n++] = strtoull(p, nullptr, 16);
        if (n == 0) continue;
        if (cmd == "pitch") {
            printf("%08x\n", B(game_pitch_ratio((int32_t)(uint32_t)v[0])));
        } else if (cmd == "db") {
            printf("%08x\n", B(game_db_gain(tables, F((uint32_t)v[0]))));
        } else if (cmd == "pan") {   // curve byte, byte 0x23, output mode, pan bits
            const PanCurve c = PanCurve::from_byte((uint8_t)v[0], (uint8_t)v[1]);
            printf("%08x\n", B(game_pan_gain(tables, c, (OutputMode)v[2], F((uint32_t)v[3]))));
        } else if (cmd == "rear") {  // curve byte, byte 0x23, x bits
            const PanCurve c = PanCurve::from_byte((uint8_t)v[0], (uint8_t)v[1]);
            printf("%08x\n", B(game_rear_gain(tables, c, F((uint32_t)v[2]))));
        } else if (cmd == "mix") {   // channels, stereo_source, curve byte, byte 0x23, mode, index, pan, span, send main, a, b
            VoiceMix m;
            m.channels = (int)(int32_t)v[0];
            m.stereo_source = (uint8_t)v[1];
            m.curve = PanCurve::from_byte((uint8_t)v[2], (uint8_t)v[3]);
            m.pan = F((uint32_t)v[6]);
            m.span = F((uint32_t)v[7]);
            m.send_main = F((uint32_t)v[8]);
            m.send_a = F((uint32_t)v[9]);
            m.send_b = F((uint32_t)v[10]);
            float out[12];
            game_mix_matrix(tables, m, (OutputMode)v[4], (int)v[5], out);
            for (int i = 0; i < 12; i++) printf("%08x%c", B(out[i]), i == 11 ? '\n' : ' ');
        } else if (cmd == "lfo_step") {   // depth speed delay range curve phase counter acc cached started wrapped ms
            Lfo l;
            l.cfg.depth = F((uint32_t)v[0]); l.cfg.speed = F((uint32_t)v[1]); l.cfg.delay = (uint32_t)v[2];
            l.cfg.range = (uint8_t)v[3]; l.cfg.curve = (uint8_t)v[4]; l.cfg.phase = (uint8_t)v[5];
            l.counter = (uint32_t)v[6]; l.acc = F((uint32_t)v[7]); l.cached = F((uint32_t)v[8]); l.started = v[9] != 0; l.wrapped = v[10] != 0;
            l.step((uint32_t)v[11]);
            printf("%08x %08x %08x %d %d\n", l.counter, B(l.acc), B(l.cached), (int)l.started, (int)l.wrapped);
        } else if (cmd == "lfo_value") {  // same fields (no ms), then the random state
            Lfo l;
            l.cfg.depth = F((uint32_t)v[0]); l.cfg.speed = F((uint32_t)v[1]); l.cfg.delay = (uint32_t)v[2];
            l.cfg.range = (uint8_t)v[3]; l.cfg.curve = (uint8_t)v[4]; l.cfg.phase = (uint8_t)v[5];
            l.counter = (uint32_t)v[6]; l.acc = F((uint32_t)v[7]); l.cached = F((uint32_t)v[8]); l.started = v[9] != 0; l.wrapped = v[10] != 0;
            SeqRandom r;
            r.state = (uint32_t)v[11];
            const float x = l.value(r);
            printf("%08x %08x %08x\n", B(x), B(l.cached), r.state);
        } else if (cmd == "porta") {      // offset total elapsed running ms
            Porta p;
            p.offset = F((uint32_t)v[0]); p.total = (int32_t)(uint32_t)v[1]; p.elapsed = (int32_t)(uint32_t)v[2]; p.running = v[3] != 0;
            const float now = p.pitch();
            p.step((int)v[4]);
            printf("%08x %08x\n", B(now), (uint32_t)p.elapsed);
        } else if (cmd == "clock") {      // timebase tempo ratio carry
            const uint32_t tb = (uint32_t)v[0], tempo = (uint32_t)v[1];
            TickRate tr;
            tr.timebase_times_tempo = (tb & 0xFF) * (tempo & 0xFFFF);
            tr.ratio = F((uint32_t)v[2]);
            float carry = F((uint32_t)v[3]);
            uint32_t ticks = 0;
            game_clock_frame(&carry, [&](bool first) { return first ? tr.first() : tr.later(); }, [&]() { return true; }, &ticks);
            printf("%u %08x\n", ticks, B(carry));
        } else if (cmd == "push") {
            TrackIn t;
            PlayerIn p;
            t.vol_f = F((uint32_t)v[0]); t.rate_f = F((uint32_t)v[1]); t.pan = F((uint32_t)v[2]); t.span = F((uint32_t)v[3]); t.pan_range = F((uint32_t)v[4]);
            t.vol_a = game_sweep_u8((uint8_t)v[5], (uint8_t)v[6], (int16_t)v[7], (int16_t)v[8]);
            t.vol_b = game_sweep_u8((uint8_t)v[9], (uint8_t)v[10], (int16_t)v[11], (int16_t)v[12]);
            t.pan_sweep = game_sweep_s8((int8_t)v[13], (int8_t)v[14], (int16_t)v[15], (int16_t)v[16]);
            t.span_sweep = game_sweep_s8((int8_t)v[17], (int8_t)v[18], (int16_t)v[19], (int16_t)v[20]);
            t.bend_sweep = game_sweep_s8((int8_t)v[21], (int8_t)v[22], (int16_t)v[23], (int16_t)v[24]);
            t.bend_range = (uint8_t)v[25]; t.send_main_byte = (uint8_t)v[26]; t.send_byte[0] = (uint8_t)v[27]; t.send_byte[1] = (uint8_t)v[28];
            t.f104 = F((uint32_t)v[29]); t.lowpass = F((uint32_t)v[30]); t.biquad_type = (int8_t)v[31];
            p.volume = F((uint32_t)v[32]); p.pitch = F((uint32_t)v[33]); p.pan = F((uint32_t)v[34]); p.span = F((uint32_t)v[35]);
            p.f24 = F((uint32_t)v[36]); p.lowpass = F((uint32_t)v[37]); p.send_main = F((uint32_t)v[38]); p.pan_range = F((uint32_t)v[39]);
            p.send[0] = F((uint32_t)v[40]); p.send[1] = F((uint32_t)v[41]); p.biquad_type = (int8_t)v[42];
            p.volume_sweep = game_sweep_u8((uint8_t)v[43], (uint8_t)v[44], (int16_t)v[45], (int16_t)v[46]);
            ChannelPush o;
            game_track_push(t, p, &o);
            printf("%08x %08x %08x %08x %08x %08x %08x %08x %08x %08x %02x\n", B(o.volume), B(o.bend), B(o.rate), B(o.pan), B(o.span), B(o.f148),
                   B(o.lowpass), B(o.send_main), B(o.send[0]), B(o.send[1]), (unsigned)(uint8_t)o.biquad_type);
        } else if (cmd == "voice") {     // player (14 fields), track (13 fields), channel
            SoundPlayerIn p;
            SoundTrackIn t;
            p.volume = F((uint32_t)v[0]); p.pitch = F((uint32_t)v[1]); p.pan = F((uint32_t)v[2]); p.span = F((uint32_t)v[3]); p.f24 = F((uint32_t)v[4]);
            p.lowpass = F((uint32_t)v[5]); p.send_main = F((uint32_t)v[6]); p.pitch2 = F((uint32_t)v[7]); p.biquad = (int8_t)v[8];
            p.send_main_byte = (uint8_t)v[9]; p.send_byte[0] = (uint8_t)v[10]; p.send_byte[1] = (uint8_t)v[11]; p.send[0] = F((uint32_t)v[12]); p.send[1] = F((uint32_t)v[13]);
            t.channels = (uint8_t)v[14]; t.volume = (uint8_t)v[15]; t.pan = (uint8_t)v[16]; t.span = (uint8_t)v[17]; t.send_main = (uint8_t)v[18];
            t.send[0] = (uint8_t)v[19]; t.send[1] = (uint8_t)v[20]; t.send_c = (uint8_t)v[21]; t.biquad = (uint8_t)v[22]; t.lowpass = (uint8_t)v[23];
            t.volume_f = F((uint32_t)v[24]); t.pan_f = F((uint32_t)v[25]); t.span_f = F((uint32_t)v[26]);
            SoundVoiceOut o;
            game_sound_voice(t, p, (int)v[27], &o);
            printf("%08x %08x %08x %08x %08x %08x %08x %08x %08x %02x %d\n", B(o.volume), B(o.pitch), B(o.pan), B(o.span), B(o.send_off), B(o.lowpass),
                   B(o.send_main), B(o.send[0]), B(o.send[1]), (unsigned)(uint8_t)o.biquad, (int)o.pan_set);
        } else if (cmd == "lphz") {      // value bits
            printf("%x\n", game_lowpass_hz(tables.filter, F((uint32_t)v[0])));
        } else if (cmd == "costurn") {   // x bits
            printf("%08x\n", B(game_cos_turn(tables.filter, F((uint32_t)v[0]))));
        } else if (cmd == "monofilt") {  // hz
            int16_t b0, a1;
            game_mono_filter(tables.filter, (uint32_t)v[0], &b0, &a1);
            printf("%04x %04x\n", (unsigned)(uint16_t)b0, (unsigned)(uint16_t)a1);
        } else if (cmd == "vfilter") {   // value bits, lowpass bits, type
            VoiceFilter f;
            game_voice_filter(tables.filter, F((uint32_t)v[0]), F((uint32_t)v[1]), (uint8_t)v[2], &f);
            printf("%d %04x %04x %d", (int)f.mono, (unsigned)(uint16_t)f.mono_b0, (unsigned)(uint16_t)f.mono_a1, (int)f.biquad);
            for (int i = 0; i < 5; i++) printf(" %04x", (unsigned)(uint16_t)f.bq[i]);
            printf("\n");
        } else {
            return 4;
        }
    }
    return 0;
}
