// What a game sound's voices are given each update: nw::snd's command 8 (0x0040D65C, sent once per update by
// 0x0040DB4C), from the sound's own parameters, its 3D part and its sound player (docs/sound.md, "A 3D sound each
// frame"). Header only, so the tests build it without the player.
#pragma once
#include <cstdint>

#include "../../crt/arm_float.h"

namespace albw_audio {

// nw::snd's MoveValue<float, int> (16 bytes on the 3DS: origin, target, frames, count), which a sound's fade, volume and
// stream track volumes move by: a straight line from `origin` to `target` over `frames` steps of the sound's update.
struct Ramp {
    float origin = 1.0f, target = 1.0f;
    int32_t frames = 0, count = 0;
    // 0x00111EA8: the target once `count` reaches `frames`, else origin + (target - origin) * count / frames, in that order.
    float value() const {
        if (count >= frames) return target;
        return (target - origin) * float(count) / float(frames) + origin;
    }
    // As 0x0040E1BC and 0x0040ECC8 set one: from where it is now to `to` over `over` steps.
    void move(float to, int32_t over) {
        origin = value();
        target = to;
        frames = over;
        count = 0;
    }
    // 0x0040D8C8: one step, until the frames are reached.
    void step() {
        if (count < frames) count++;
    }
};

// What the game's update gives a 3D sound each frame (game/sound/sound_parts.h, SoundAmbient3D): the AmbientParam its
// manager filled (+0x30 to +0x4C) and its sound actor's volume, pitch and pan (+0x58 to +0x60). A sound with no 3D part
// keeps these values, which change nothing.
struct SoundAmbient {
    float volume = 1.0f;         // +0x30
    float pitch = 1.0f;          // +0x34
    float pan = 0.0f;            // +0x38
    float span = 0.0f;           // +0x3C
    float send = 0.0f;           // +0x40: added to the send to effect bus A
    float lowpass = 0.0f;        // +0x44: added to the one-pole filter value
    float filter = 0.0f;         // +0x48: the biquad filter's value
    int32_t filter_kind = -1;    // +0x4C: the biquad filter's kind (-1: the track's own)
    float actor_volume = 1.0f;   // +0x58
    float actor_pitch = 1.0f;    // +0x5C
    float actor_pan = 0.0f;      // +0x60
};

// What a sound player gives each sound on it (nw::snd's SoundPlayer +0x3C to +0x54), as its constructor (0x00407FA4)
// leaves it: it changes nothing. The game changes them for the music (docs/sound.md, "What a sound player does to its
// sounds").
struct PlayerSettings {
    float volume = 1.0f;               // +0x3C: the volume is multiplied by it
    float lowpass = 0.0f;              // +0x40: added to the one-pole filter value
    int32_t biquad_kind = -1;          // +0x44: the biquad filter's kind (-1: the 3D part's); 2 lets the high notes through
    float biquad_value = 0.0f;         // +0x48: that filter's value
    float main_send = 0.0f;            // +0x4C: added to the main send
    float fx_send[2] = {0.0f, 0.0f};   // +0x50, +0x54: added to the sends to effect buses A and B
};

// The sound's own parameters the game sets (nw::snd's BasicSound +0xC8 to +0xE4; docs/sound.md, "The sound's parameters"),
// and its 3D part.
struct SoundParams {
    float pan = 0.0f;               // +0xC8 (0x0040DB44): added to the pan
    float pitch = 1.0f;             // +0xCC (0x0040E1A8): the pitch is multiplied by it
    float lowpass = 0.0f;           // +0xD0 (0x0040D5E4): added to the voices' one-pole filter value
    float main_send = 0.0f;         // +0xD8 (0x0040D5EC): added to the main send
    float fx_send[2] = {0.0f, 0.0f};   // +0xDC, +0xE0 (0x0040E1B0): added to the sends to effect buses A and B
    float surround_pan = 0.0f;      // +0xE4 (0x0040D8C0): added to the surround pan (heard only in surround output)
    int32_t biquad_kind = -1;       // +0x9A, a signed byte: the biquad filter's kind (-1: the sound player's)
    float biquad_value = 0.0f;      // +0xD4: that filter's value
    // Command 0x0B's byte (0x0040D864, set at the start from the sound info's optional value 0x11, 0x0040AD9C): the sequence
    // player keeps it (+0x2E, 0x0040FC7C) and gives it to each track it opens (+0x79, 0x0041BF28), whose voices take it as
    // the pan curve's byte +0x23 (0x00417A08, 0x004143C0): with it set, surround output uses the first curve set.
    uint8_t track_byte = 0;
    SoundAmbient ambient;
};

// Command 8 (+0x14 to +0x38), which 0x0040FC8C copies into the sound's player: its volume, pitch, pan, surround pan,
// one-pole filter value (+0x24), biquad kind and value (0x0041959C: +0x2C as a byte, +0x28), main send and the sends to
// effect buses A and B (0x004195A8: +0x38, +0x3C).
struct SoundCommand {
    float volume, pitch, pan, span, lowpass;
    int32_t biquad_kind;
    float biquad_value, main_send, send[2];
};

// 0x0040D65C, with what ours never sets at the values 0x0040D440 gives it: the sound's +0xC4 (1), its +0x84 ramp (1)
// and +0x9E (0, so never silenced). `volume`, `fade` and `pause` are the ramps' values (+0xB4, +0x64, +0x74,
// Ramp::value). Each sum and product in the original's order. One biquad filter: the sound's own, else its player's,
// else the 3D part's.
inline SoundCommand sound_command(const PlayerSettings& player, float volume, float fade, float pause,
                                  const SoundParams& own) {
    auto v = [](float x) { return albw_f32_canon(x); };
    const SoundAmbient& a = own.ambient;
    SoundCommand c;
    float g = v(player.volume * v(1.0f * 1.0f));
    g = v(volume * g);
    g = v(fade * g);
    g = v(pause * g);
    g = v(1.0f * g);
    g = v(a.volume * g);
    c.volume = v(a.actor_volume * g);
    c.pitch = v(a.actor_pitch * v(a.pitch * own.pitch));
    c.pan = v(a.actor_pan + v(a.pan + own.pan));
    c.span = v(a.span + own.surround_pan);
    c.lowpass = v(player.lowpass + v(a.lowpass + own.lowpass));
    c.biquad_kind = own.biquad_kind;
    c.biquad_value = own.biquad_value;
    if (c.biquad_kind == -1) {
        c.biquad_kind = player.biquad_kind;
        c.biquad_value = player.biquad_value;
        if (c.biquad_kind == -1) {
            c.biquad_kind = a.filter_kind;
            c.biquad_value = a.filter;
        }
    }
    c.main_send = v(player.main_send + own.main_send);
    c.send[0] = v(v(v(0.0f + own.fx_send[0]) + player.fx_send[0]) + a.send);
    c.send[1] = v(v(0.0f + own.fx_send[1]) + player.fx_send[1]);
    return c;
}

}  // namespace albw_audio
