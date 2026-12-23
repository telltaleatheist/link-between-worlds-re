#include "sound_player.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "../../crt/arm_float.h"

namespace albw_audio {

using mixer::Format;
using mixer::Mixer;
using mixer::WaveBuffer;

struct SoundPlayer::Asset {
    std::vector<std::vector<uint8_t>> raw;      // per channel, the encoded bytes from the start
    std::vector<std::vector<int16_t>> pcm;      // per channel, decoded (only when a loop cannot start on an ADPCM frame)
};

namespace {
constexpr int kPriority = 128;   // one priority for every sound (the game's own priorities are not read: docs/sound.md)
}


// The sequencer's voices as mixer voices. A sequence voice is a `Playing` in playing_ with its handle, so the mixer taking a voice
// back (on_drop) and reap() treat it like any other.
class SoundPlayer::MixerSink : public SeqSink {
public:
    MixerSink(SoundPlayer* sp, float scale, SoundRef owner) : sp_(sp), scale_(scale), owner_(owner) {}
    uint32_t voice_start(uint32_t archive_item, uint32_t wave_index, int priority) override {
        if (item_type(archive_item) != kItemWaveArchive) return 0;
        CsarWaveRef r;
        r.archive_index = item_index(archive_item);
        r.wave_index = wave_index;
        CsarFileView v;
        if (!sp_->csar_.wave_view(r, &v)) return 0;
        WaveInfo info;
        if (cwav_read(v.data, v.size, &info) != WaveStatus::Ok) return 0;
        Playing play;
        if (sp_->build(info, v.data, v.size, 0.0f, 1.0f, 0.0f, std::max(0, std::min(priority, 0x7FFF)), &play) != PlayStatus::Ok) return 0;
        play.seq_handle = sp_->next_handle_++;
        play.owner = owner_;
        play.scale = scale_;
        sp_->playing_.push_back(play);
        return play.seq_handle;
    }
    void voice_update(uint32_t handle, float pitch, float gl, float gr) override {
        Playing* p = find(handle);
        if (!p) return;
        for (size_t i = 0; i < p->voices.size(); i++) {
            const int v = p->voices[i];
            if (!sp_->mixer_->allocated(v)) continue;
            float gains[mixer::kMixGains] = {};
            if (p->channels == 1) { gains[0] = gl; gains[1] = gr; }
            else gains[i % 2] = i % 2 == 0 ? gl : gr;
            sp_->mixer_->set_mix(v, gains);
            sp_->mixer_->set_pitch(v, pitch);
            sp_->mixer_->set_volume(v, scale_ * sp_->gain(owner_, 0));
        }
    }
    void voice_update_mix(uint32_t handle, float pitch, const SeqVoiceMix& m) override {
        Playing* p = find(handle);
        if (!p) return;
        for (size_t i = 0; i < p->voices.size(); i++) {
            const int v = p->voices[i];
            if (!sp_->mixer_->allocated(v)) continue;
            float gains[mixer::kMixGains];
            for (int k = 0; k < mixer::kMixGains; k++) gains[k] = m.gain[k];
            sp_->mixer_->set_mix(v, gains);
            sp_->mixer_->set_pitch(v, pitch);
            sp_->mixer_->set_volume(v, scale_ * sp_->gain(owner_, 0));
            sp_->mixer_->set_mono_filter(v, m.filter.mono, m.filter.mono_b0, m.filter.mono_a1);
            sp_->mixer_->set_biquad(v, m.filter.biquad, m.filter.bq);
        }
    }
    void voice_stop(uint32_t handle) override {
        for (size_t i = 0; i < sp_->playing_.size(); i++) {
            if (sp_->playing_[i].seq_handle != handle) continue;
            for (int v : sp_->playing_[i].voices) sp_->mixer_->free_voice(v);
            sp_->playing_.erase(sp_->playing_.begin() + (long)i);
            return;
        }
    }
    bool voice_alive(uint32_t handle) override {
        Playing* p = find(handle);
        if (!p) return false;
        for (int v : p->voices) if (sp_->mixer_->allocated(v) && sp_->mixer_->busy(v)) return true;
        return false;
    }

private:
    Playing* find(uint32_t handle) {
        for (Playing& p : sp_->playing_) if (p.seq_handle == handle) return &p;
        return nullptr;
    }
    SoundPlayer* sp_;
    float scale_;
    SoundRef owner_;
};

struct SoundPlayer::SeqPlay {
    SeqFile file;
    std::vector<Bank> banks;
    std::vector<const Bank*> bank_ptrs;
    SeqTables tables;
    std::unique_ptr<MixerSink> sink;
    Sequencer seq;
    SoundRef owner = 0;
    bool paused = false;   // command 7: the sequence does not advance while its sound is paused
};

// The game's two effects on the DSP's effect buses, with the values its start-up sets (0x25B1B4): a reverb on bus 0 (5 ms early, 1200 ms
// fused, 15 ms pre-delay, coloration 0.5, damping 0.75, early gain 0.8, fused gain 0.9) and a delay on bus 1 (260 ms, feedback 0.6,
// damping 0.6, surround), both returned at 1.0 (0x3DE188).
SoundPlayer::SoundPlayer(mixer::Mixer* mixer, bool effects) : mixer_(mixer) {
    if (!effects) return;
    mixer::ReverbParams r;
    r.early_ms = 5; r.fused_ms = 1200; r.predelay_ms = 15;
    r.coloration = 0.5f; r.damping = 0.75f; r.early_gain = 0.8f; r.fused_gain = 0.9f;
    mixer_->set_aux_reverb(0, r);
    mixer::DelayParams d;
    d.delay_ms = 260; d.feedback = 0.6f; d.damping = 0.6f; d.surround = true;
    mixer_->set_aux_delay(1, d);
    mixer_->set_aux_return(0, 1.0f);
    mixer_->set_aux_return(1, 1.0f);
}
SoundPlayer::~SoundPlayer() { stop_all(); }

CsarStatus SoundPlayer::load_archive(const uint8_t* data, size_t size) {
    stop_all();
    have_ = false;
    const CsarStatus st = csar_.parse(data, size);
    have_ = st == CsarStatus::Ok;
    return st;
}

// The mixer took `voice` back (it has already freed it): the sound that owned it stops, its other voices are freed.
void SoundPlayer::on_drop(void* user, int voice) {
    SoundPlayer* self = (SoundPlayer*)user;
    for (size_t i = 0; i < self->playing_.size(); i++) {
        bool mine = false;
        for (int v : self->playing_[i].voices) mine = mine || v == voice;
        if (!mine) continue;
        for (int v : self->playing_[i].voices) if (v != voice) self->mixer_->free_voice(v);
        self->playing_.erase(self->playing_.begin() + (long)i);
        return;
    }
}

void SoundPlayer::stop_all() {
    for (auto& s : seqs_) s->seq.stop();
    seqs_.clear();
    for (Playing& p : playing_) for (int v : p.voices) mixer_->free_voice(v);
    playing_.clear();
    for (const Sound& s : sounds_) ended_.push_back(s.ref);
    sounds_.clear();
}

void SoundPlayer::reap() {
    for (size_t i = 0; i < playing_.size();) {
        bool busy = false;
        for (int v : playing_[i].voices) busy = busy || (mixer_->allocated(v) && mixer_->busy(v));
        if (busy) { i++; continue; }
        for (int v : playing_[i].voices) mixer_->free_voice(v);
        playing_.erase(playing_.begin() + (long)i);
    }
}

PlayStatus SoundPlayer::build(const WaveInfo& info, const uint8_t* file, size_t size, float volume, float pitch, float pan, int priority, Playing* out,
                              const CsarSound* snd, uint32_t from) {
    const std::vector<CsarStreamTrack>* tracks = snd ? &snd->tracks : nullptr;
    if (!have_tables_) return PlayStatus::NoTables;
    if (info.encoding == WaveEncoding::ImaAdpcm) return PlayStatus::UnsupportedEncoding;
    auto asset = std::make_shared<Asset>();
    const bool adpcm = info.encoding == WaveEncoding::DspAdpcm;
    const bool aligned = !adpcm || info.loop_start % 14 == 0;
    // A start past the first sample decodes ADPCM to PCM, so the voice starts on that sample with the decoder's history right.
    const bool pcm_path = (info.loop && !aligned) || (adpcm && from != 0);
    if (from >= info.sample_count && from != 0) return PlayStatus::BadFile;
    for (int c = 0; c < info.channels; c++) {
        if (pcm_path) {
            asset->pcm.emplace_back();
            if (!wave_decode_channel(info, file, size, c, &asset->pcm.back())) return PlayStatus::BadFile;
        } else {
            asset->raw.emplace_back();
            if (!wave_channel_bytes(info, file, size, c, 0, &asset->raw.back())) return PlayStatus::BadFile;
        }
    }
    Playing play;
    play.asset = asset;
    play.channels = info.channels;
    play.start = from;
    // Each channel is a voice on a track of one or two channels (game 0x41A728): the track's volume, pan and span go through the game's
    // arithmetic, then the pan curves and the mix matrix (0x414038). A stream's tracks come from its entry in the archive; a wave's one
    // track is its own channels. A stream with more than two channels and no tracks alternates its channels left and right.
    play.base.pan = pan;
    play.base.pitch2 = pitch;   // the wave's own pitch, which command 8's multiplies (game_sound_voice)
    if (snd) { play.base.send_main_byte = snd->send_main; play.base.send_byte[0] = snd->send_a; play.base.send_byte[1] = snd->send_b; }
    auto voice_in = [&](int c) {
        VoiceIn in;
        in.ti.send_c = 64;   // the lowpass byte at its middle (0x40) leaves the one-pole filter open
        in.j = c;
        if (tracks && !tracks->empty()) {
            const CsarStreamTrack* tk = nullptr;
            for (size_t t = 0; t < tracks->size(); t++)
                for (size_t q = 0; q < (*tracks)[t].channels.size(); q++)
                    if ((*tracks)[t].channels[q] == c) { tk = &(*tracks)[t]; in.j = (int)q; in.track = (int)t; }
            if (!tk) { in.silent = true; return in; }   // a channel no track holds is not played
            in.ti.channels = (uint8_t)tk->channels.size();
            in.ti.volume = tk->volume;
            in.ti.pan = tk->pan;
            in.ti.span = tk->span;
            in.ti.send_main = tk->send_main;
            in.ti.send[0] = tk->send_a;
            in.ti.send[1] = tk->send_b;
            in.ti.send_c = tk->lowpass_freq;
            in.ti.biquad = tk->biquad_type;
            in.ti.lowpass = tk->biquad_value;
        } else if (info.channels > 2) {
            in.alternate = c % 2 == 0 ? 0 : 1;
        } else {
            in.ti.channels = (uint8_t)info.channels;
        }
        return in;
    };

    const uint32_t end = info.sample_count;
    const uint32_t body = info.loop ? info.loop_start : 0;
    const uint32_t head_end = !info.loop ? end : (body == 0 ? end : body);
    for (int c = 0; c < info.channels; c++) {
        const VoiceIn in = voice_in(c);   // the stream track this channel is on: the last that names it
        play.voice_in.push_back(in);
        play.voice_track.push_back(in.track);
        const int v = mixer_->alloc_voice(priority, &SoundPlayer::on_drop, this);
        if (v < 0) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
        play.voices.push_back(v);
        mixer_->set_channels(v, 1);
        mixer_->set_rate(v, (int32_t)info.sample_rate);
        mixer_->set_pitch(v, pitch);
        mixer_->set_volume(v, volume);
        float gains[mixer::kMixGains];
        VoiceFilter flt;
        voice_mix(in, play.base, nullptr, gains, &flt);
        mixer_->set_mix(v, gains);
        mixer_->set_mono_filter(v, flt.mono, flt.mono_b0, flt.mono_a1);
        mixer_->set_biquad(v, flt.biquad, flt.bq);
        const WaveAdpcm& a = info.adpcm[c];
        Format f = Format::Pcm16;
        const void* base = nullptr;
        size_t unit = 2;
        if (pcm_path) {
            base = asset->pcm[c].data();
        } else {
            base = asset->raw[c].data();
            f = info.encoding == WaveEncoding::Pcm8 ? Format::Pcm8 : info.encoding == WaveEncoding::Pcm16 ? Format::Pcm16 : Format::Adpcm;
            unit = info.encoding == WaveEncoding::Pcm16 ? 2 : 1;
        }
        mixer_->set_format(v, f);
        if (f == Format::Adpcm) mixer_->set_adpcm_coefs(v, a.coefs);
        auto at = [&](uint32_t sample) -> const void* {
            if (f == Format::Adpcm) return (const uint8_t*)base + (size_t)(sample / 14) * 8;
            return (const uint8_t*)base + (size_t)sample * unit;
        };
        // The first pass: from `from` to the loop start (or the end); a start inside the loop plays from there to the end first.
        const uint32_t first_end = from < head_end ? head_end : end;
        WaveBuffer head;
        head.data = at(from);
        head.length = first_end - from;
        head.loop = false;
        head.id = 1;
        if (f == Format::Adpcm) { head.has_context = true; head.context.pred_scale = a.pred_scale; head.context.y1 = a.yn1; head.context.y2 = a.yn2; }
        if (head.length > 0 && !mixer_->append(v, head)) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
        if (info.loop && end > body) {
            WaveBuffer lp;
            lp.data = at(body);
            lp.length = end - body;
            lp.loop = true;
            lp.id = 2;
            if (f == Format::Adpcm) { lp.has_context = true; lp.context.pred_scale = a.loop_pred_scale; lp.context.y1 = a.loop_yn1; lp.context.y2 = a.loop_yn2; }
            // a loop that starts at 0 repeats the whole sound: its first pass is the head above, the repeats are this
            if (!mixer_->append(v, lp)) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
        }
    }
    for (int v : play.voices) mixer_->set_state(v, mixer::State::Play);
    *out = play;
    return PlayStatus::Ok;
}

PlayStatus SoundPlayer::start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch, const CsarSound* snd, SoundRef owner,
                              uint32_t from) {
    Playing play;
    const float scale = (float)volume / 127.0f;
    const PlayStatus st = build(info, file, size, scale, pitch, 0.0f, kPriority, &play, snd, from);
    if (st != PlayStatus::Ok) return st;
    play.owner = owner;
    play.scale = scale;
    playing_.push_back(play);
    return st;
}

void SoundPlayer::run_frame() {
    for (size_t i = 0; i < seqs_.size();) {
        if (seqs_[i]->paused) { i++; continue; }
        seqs_[i]->seq.run_frame();
        if (!seqs_[i]->seq.finished()) { i++; continue; }
        seqs_[i]->seq.stop();
        seqs_.erase(seqs_.begin() + (long)i);
    }
}

bool SoundPlayer::set_sequence_tables_from_code(const uint8_t* code, size_t size) {
    SeqTables t;
    if (!SeqTables::from_game_code(code, size, &t)) {
        fprintf(stderr, "sound: the sequence envelope tables could not be read from the game's code; sequences will not play\n");
        return false;
    }
    set_sequence_tables(t);
    return true;
}

PlayStatus SoundPlayer::start_sequence(const CsarSound& s, SoundRef owner) {
    if (!have_tables_) return PlayStatus::NoTables;
    CsarFileView v;
    if (!csar_.file_view(s.file_id, &v)) return PlayStatus::MissingFile;
    auto sp = std::make_unique<SeqPlay>();
    if (sp->file.parse(v.data, v.size) != SeqStatus::Ok) return PlayStatus::BadSequence;
    // the banks the sound names; one that cannot be read leaves its slot empty and its notes dropped
    sp->banks.resize(s.seq_banks.size());
    for (size_t i = 0; i < s.seq_banks.size(); i++) {
        const uint32_t id = s.seq_banks[i];
        CsarFileView bv;
        const bool ok = item_type(id) == kItemBank && item_index(id) < csar_.banks().size() && csar_.file_view(csar_.banks()[item_index(id)].file_id, &bv) &&
                        sp->banks[i].parse(bv.data, bv.size) == BankStatus::Ok;
        sp->bank_ptrs.push_back(ok ? &sp->banks[i] : nullptr);
    }
    sp->tables = tables_;
    sp->owner = owner;
    sp->sink.reset(new MixerSink(this, (float)s.volume / 127.0f, owner));
    Sequencer::Config c;
    c.code = sp->file.code();
    c.code_size = sp->file.code_size();
    c.start = s.seq_start;
    c.track_mask = s.seq_alloc_mask | 1;   // track 0 is always the sequence's own
    c.banks = sp->bank_ptrs.data();
    c.bank_count = (int)sp->bank_ptrs.size();
    c.tables = &sp->tables;
    c.output = output_;
    c.sink = sp->sink.get();
    c.globals = &seq_globals_;
    c.priority = s.seq_priority;
    if (const Sound* so = find_sound(owner)) c.track_byte = so->params.track_byte;
    if (!sp->seq.start(c)) return PlayStatus::BadSequence;
    seqs_.push_back(std::move(sp));
    return PlayStatus::Ok;
}

PlayStatus SoundPlayer::play_by_name(const std::string& name) {
    if (!have_) return PlayStatus::NoArchive;
    const uint32_t id = csar_.find(name);
    if (id == 0xFFFFFFFFu) return PlayStatus::UnknownName;
    return start_id(id, StartParams(), 0);
}

PlayStatus SoundPlayer::start_id(uint32_t id, const StartParams& params, SoundRef owner) {
    if (!have_) return PlayStatus::NoArchive;
    if (item_type(id) != kItemSound || item_index(id) >= csar_.sounds().size()) return PlayStatus::NotASound;
    const CsarSound& s = csar_.sounds()[item_index(id)];
    if (s.kind == SoundKind::Sequence) return start_sequence(s, owner);
    if (s.kind == SoundKind::Stream) {
        if (s.file_id >= csar_.files().size() || csar_.files()[s.file_id].kind != CsarFile::External || !ext_) return PlayStatus::MissingFile;
        std::vector<uint8_t> bytes;
        if (!ext_(ext_user_, csar_.files()[s.file_id].path, &bytes)) return PlayStatus::MissingFile;
        WaveInfo info;
        if (cstm_read(bytes.data(), bytes.size(), &info) != WaveStatus::Ok) return PlayStatus::BadFile;
        if (Sound* so = find_sound(owner)) {   // what 0x0056D5AC hands the game (sound_player.h, StreamDetail)
            so->detail.loop = info.loop;
            so->detail.sample_rate = info.sample_rate;
            so->detail.loop_start = info.loop_start;
            so->detail.loop_end = info.sample_count;
        }
        return start(info, bytes.data(), bytes.size(), s.volume, 1.0f, &s, owner, params.start_sample);
    }
    CsarWaveRef r;
    CsarFileView v;
    if (!csar_.resolve_wave(s, &r) || !csar_.wave_view(r, &v)) return PlayStatus::BadFile;
    WaveInfo info;
    if (cwav_read(v.data, v.size, &info) != WaveStatus::Ok) return PlayStatus::BadFile;
    return start(info, v.data, v.size, s.volume, r.pitch, nullptr, owner, params.start_sample);
}

// ---- The game's sounds (sound_player.h, "The sounds the game starts and holds") ----

SoundPlayer::Sound* SoundPlayer::find_sound(SoundRef ref) {
    for (Sound& s : sounds_) if (s.ref == ref && ref != 0) return &s;
    return nullptr;
}

const SoundPlayer::Sound* SoundPlayer::find_sound(SoundRef ref) const {
    for (const Sound& s : sounds_) if (s.ref == ref && ref != 0) return &s;
    return nullptr;
}

PlayStatus SoundPlayer::start_item(uint32_t item, const StartParams& params, SoundRef* out) {
    *out = 0;
    if (!have_) return PlayStatus::NoArchive;
    if (item_type(item) != kItemSound || item_index(item) >= csar_.sounds().size()) return PlayStatus::NotASound;
    const CsarSound& cs = csar_.sounds()[item_index(item)];
    Sound s;
    s.ref = next_ref_++;
    s.params.track_byte = cs.track_byte;   // 0x0040ADA4: command 0x0B at the start
    if (cs.kind == SoundKind::Stream) {
        s.stream = true;
        s.track_count = cs.tracks.size();
        const size_t n = std::min<size_t>(cs.tracks.size(), 4);
        s.tracks = n == 0 ? 1u : (1u << n) - 1u;   // a stream with no tracks in its entry plays as one track
    }
    sounds_.push_back(s);
    const PlayStatus st = start_id(item, params, s.ref);
    if (st != PlayStatus::Ok) {
        sounds_.pop_back();
        return st;
    }
    *out = s.ref;
    return st;
}

bool SoundPlayer::alive(SoundRef ref) const { return find_sound(ref) != nullptr; }

void SoundPlayer::stop(SoundRef ref, int32_t frames) {
    Sound* s = find_sound(ref);
    if (!s) return;
    if (frames == 0 || s->pause_state == 2) {   // 0x001110CC: no fade, or paused: the sound shut down at once
        end_sound(ref);
        return;
    }
    // 0x001110EC: the fade's frames are `frames` times where the fade is now, converted as vcvt.s32.f32 does.
    const int32_t over = albw_f32_to_s32(s->fade.value() * float(frames));
    s->fade.move(0.0f, over);
    // 0x0011114C to 0x0011115C: a pause or a resume under way is over, the pause ramp left where it is; voices a resume
    // has not let go of yet (+0x9F) stay paused.
    s->pause_state = 0;
    s->resume = false;
    s->stopping = true;
}

void SoundPlayer::set_volume(SoundRef ref, float volume, int32_t frames) {
    Sound* s = find_sound(ref);
    if (!s) return;
    if (volume < 0.0f) volume = 0.0f;   // 0x0040E1C8; a NaN is kept
    s->volume.move(volume, frames);
}

float SoundPlayer::volume(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    return s ? s->volume.value() : 1.0f;
}

void SoundPlayer::set_tempo_ratio(SoundRef ref, float ratio) {
    for (auto& q : seqs_)
        if (ref && q->owner == ref) q->seq.set_tempo_ratio(ratio);
}

void SoundPlayer::set_track_volume(SoundRef ref, uint32_t mask, float volume, int32_t frames) {
    Sound* s = find_sound(ref);
    if (!s || !s->stream) return;
    if (volume < 0.0f) volume = 0.0f;   // 0x0040ECEC
    const uint32_t m = mask & s->tracks;   // 0x0040ECE8: only the tracks the stream has
    for (int t = 0; t < 4; t++)
        if (m & (1u << t)) s->track[t].move(volume, frames);
}

float SoundPlayer::gain(SoundRef owner, int track) const {
    const Sound* s = find_sound(owner);
    if (!s) return 1.0f;
    // Command 8's volume (0x0040D698): the player's volume, the volume ramp, the fade, the pause ramp, then the 3D part's
    // volume and the sound actor's (sound_command.h); the stream's track ramp after (0x0040EC00).
    float g = command(*s).volume;
    if (s->stream && track >= 0 && track < 4) g = s->track[track].value() * g;
    return g;
}

SoundCommand SoundPlayer::command(const Sound& s) const {
    return sound_command(s.player, s.volume.value(), s.fade.value(), s.pause.value(), s.params);
}

// The voice's input with the sound's command 8 (0x0040D65C, sound_command.h) in place of the player's fields, as
// 0x0040FC8C copies it, and a stream track's pan and surround pan (0x2C, 0x2D) in place of the track's.
void SoundPlayer::voice_mix(const VoiceIn& in, const SoundPlayerIn& base, const Sound* s, float gains[mixer::kMixGains],
                            VoiceFilter* flt, float* pitch) const {
    for (int k = 0; k < mixer::kMixGains; k++) gains[k] = 0.0f;
    *flt = VoiceFilter();
    SoundPlayerIn pi = base;
    const SoundCommand c = s ? command(*s) : SoundCommand{};
    if (s) pi.pitch = c.pitch;
    // 0x0041A728's pitch (seq_math.h game_sound_voice), the same for every voice of the sound.
    if (pitch) *pitch = albw_f32_canon(pi.pitch2 * pi.pitch);
    if (in.silent) return;
    if (in.alternate >= 0) {
        gains[in.alternate] = 1.0f;
        return;
    }
    SoundTrackIn ti = in.ti;
    if (s) {
        pi.pan = c.pan;
        pi.span = c.span;
        pi.f24 = c.lowpass;
        pi.lowpass = c.biquad_value;
        pi.biquad = (int8_t)c.biquad_kind;
        pi.send_main = c.main_send;
        pi.send[0] = c.send[0];
        pi.send[1] = c.send[1];
        if (s->stream && in.track >= 0 && in.track < 4) {
            ti.pan_f = s->track_pan[in.track];
            ti.span_f = s->track_span[in.track];
        }
    }
    SoundVoiceOut vo;
    game_sound_voice(ti, pi, in.j, &vo);
    VoiceMix m;
    m.channels = 1;
    m.pan = vo.pan;
    m.span = vo.span;
    m.send_main = vo.send_main;
    m.send_a = vo.send[0];
    m.send_b = vo.send[1];
    float out[12];
    game_mix_matrix(tables_.snd, m, output_, 0, out);
    for (int k = 0; k < mixer::kMixGains; k++) gains[k] = out[k] * vo.volume;
    game_voice_filter(tables_.snd.filter, vo.send_off, vo.lowpass, (uint8_t)vo.biquad, flt);
}

void SoundPlayer::apply_params(Playing& p, const Sound& s) {
    if (p.seq_handle || p.voice_in.size() != p.voices.size()) return;   // a sequence's voices are mixed by its sequencer
    for (size_t i = 0; i < p.voices.size(); i++) {
        const int v = p.voices[i];
        if (!mixer_->allocated(v)) continue;
        float gains[mixer::kMixGains];
        VoiceFilter flt;
        float pitch;
        voice_mix(p.voice_in[i], p.base, &s, gains, &flt, &pitch);
        mixer_->set_pitch(v, pitch);
        mixer_->set_mix(v, gains);
        mixer_->set_mono_filter(v, flt.mono, flt.mono_b0, flt.mono_a1);
        mixer_->set_biquad(v, flt.biquad, flt.bq);
    }
}

void SoundPlayer::set_voices_paused(SoundRef ref, bool paused) {
    for (Playing& p : playing_) {
        if (p.owner != ref) continue;
        for (int v : p.voices)
            if (mixer_->allocated(v) && mixer_->state(v) == (paused ? mixer::State::Play : mixer::State::Pause))
                mixer_->set_state(v, paused ? mixer::State::Pause : mixer::State::Play);
    }
    for (auto& q : seqs_)
        if (q->owner == ref) q->paused = paused;
}

void SoundPlayer::set_params(SoundRef ref, const SoundParams& params) {
    if (Sound* s = find_sound(ref)) s->params = params;
}

// 0x0040DA3C. The frames: the ramp's value now (on) or 1 less it (off) times `frames`, converted as vcvt.s32.f32 does,
// at least 1; the ramp moves from where it is now.
void SoundPlayer::pause(SoundRef ref, bool on, int32_t frames) {
    Sound* s = find_sound(ref);
    if (!s) return;
    const uint8_t st = s->pause_state;
    if (on) {
        if (st == 2 || st > 3) return;
        int32_t over = albw_f32_to_s32(s->pause.value() * float(frames));
        if (over <= 0) over = 1;
        s->pause.move(0.0f, over);
        s->pause_state = 1;
        s->resume = false;
    } else {
        if (st == 0 || st > 3) return;
        int32_t over = albw_f32_to_s32((1.0f - s->pause.value()) * float(frames));
        if (over <= 0) over = 1;
        s->pause.move(1.0f, over);
        s->pause_state = 3;
        s->resume = true;
    }
}

uint8_t SoundPlayer::pause_state(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    return s ? s->pause_state : 0;
}

int32_t SoundPlayer::pause_frames_left(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    return s && s->pause.count < s->pause.frames ? s->pause.frames - s->pause.count : 0;
}

// 0x0041A294 and 0x0041AA08: track i of the mask's bits, while i is below the stream's track count.
void SoundPlayer::set_track_pan(SoundRef ref, uint32_t mask, float pan) {
    Sound* s = find_sound(ref);
    if (!s || !s->stream) return;
    for (size_t i = 0; i < s->track_count && mask; i++, mask >>= 1)
        if ((mask & 1) && i < 4) s->track_pan[i] = pan;
}

void SoundPlayer::set_track_span(SoundRef ref, uint32_t mask, float span) {
    Sound* s = find_sound(ref);
    if (!s || !s->stream) return;
    for (size_t i = 0; i < s->track_count && mask; i++, mask >>= 1)
        if ((mask & 1) && i < 4) s->track_span[i] = span;
}

bool SoundPlayer::stream_detail(SoundRef ref, StreamDetail* out) const {
    const Sound* s = find_sound(ref);
    if (!s || !s->stream) return false;
    *out = s->detail;
    return true;
}

// Where the stream's first voice is: its first buffer starts at the start offset, the loop buffer at the loop start.
int32_t SoundPlayer::stream_position(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    if (!s || !s->stream) return -1;
    for (const Playing& p : playing_) {
        if (p.owner != ref) continue;
        for (int v : p.voices) {
            if (!mixer_->allocated(v)) continue;
            const uint32_t id = mixer_->play_buffer(v);
            const uint32_t at = mixer_->play_position(v);
            if (id == 2) return int32_t(s->detail.loop_start + at);
            if (id == 1) return int32_t(p.start + at);
        }
    }
    return -1;
}

void SoundPlayer::apply_gain(Playing& p) {
    for (size_t i = 0; i < p.voices.size(); i++) {
        const int v = p.voices[i];
        if (!mixer_->allocated(v)) continue;
        const int track = i < p.voice_track.size() ? p.voice_track[i] : 0;
        mixer_->set_volume(v, p.scale * gain(p.owner, track));
    }
}

void SoundPlayer::end_sound(SoundRef ref) {
    for (size_t i = 0; i < seqs_.size();) {
        if (seqs_[i]->owner != ref) { i++; continue; }
        seqs_[i]->seq.stop();
        seqs_.erase(seqs_.begin() + (long)i);
    }
    for (size_t i = 0; i < playing_.size();) {
        if (playing_[i].owner != ref) { i++; continue; }
        for (int v : playing_[i].voices) mixer_->free_voice(v);
        playing_.erase(playing_.begin() + (long)i);
    }
    for (size_t i = 0; i < sounds_.size(); i++)
        if (sounds_[i].ref == ref) {
            sounds_.erase(sounds_.begin() + (long)i);
            ended_.push_back(ref);
            return;
        }
}

void SoundPlayer::update() {
    std::vector<SoundRef> done;
    for (Sound& s : sounds_) {
        // 0x0040DCD8: fading to the pause steps only the pause ramp; fading back steps it and then the others; paused,
        // nothing steps.
        if (s.pause_state == 1 || s.pause_state == 3) s.pause.step();
        if (s.pause_state == 0 || s.pause_state == 3) {
            // 0x0040D8C8 (and 0x0040ED7C's tracks for a stream): each ramp one step.
            s.fade.step();
            s.volume.step();
            if (s.stream)
                for (int t = 0; t < 4; t++)
                    if (s.tracks & (1u << t)) s.track[t].step();
        }
    }
    for (Playing& p : playing_)
        if (p.owner) {
            if (const Sound* s = find_sound(p.owner)) apply_params(p, *s);
            apply_gain(p);
        }
    for (auto& q : seqs_)
        if (const Sound* s = find_sound(q->owner)) {
            q->seq.set_player_command(command(*s));
            q->seq.set_track_byte(s->params.track_byte);
        }
    for (Sound& s : sounds_) {
        // 0x0040DF08: the fade to the pause done, the voices pause (command 7 with 1); the fade back done, playing again.
        if (s.pause_state == 1 && s.pause.count >= s.pause.frames) {
            set_voices_paused(s.ref, true);
            s.pause_state = 2;
        } else if (s.pause_state == 3 && s.pause.count >= s.pause.frames) {
            s.pause_state = 0;
        }
        // 0x0040DF90: a resume's voices go on at the update after it (command 7 with 0).
        if (s.resume) {
            set_voices_paused(s.ref, false);
            s.resume = false;
        }
    }
    for (const Sound& s : sounds_) {
        // 0x0040DE90: a stop's fade that has reached its frames ends the sound.
        if (s.stopping && s.fade.count >= s.fade.frames) { done.push_back(s.ref); continue; }
        // A sound with nothing left playing has ended on its own.
        bool any = false;
        for (const Playing& p : playing_) {
            if (p.owner != s.ref) continue;
            for (int v : p.voices) any = any || (mixer_->allocated(v) && mixer_->busy(v));
        }
        for (const auto& q : seqs_) any = any || q->owner == s.ref;
        if (!any) done.push_back(s.ref);
    }
    for (SoundRef r : done) end_sound(r);
}

std::vector<SoundRef> SoundPlayer::take_ended() {
    std::vector<SoundRef> out;
    out.swap(ended_);
    return out;
}

float SoundPlayer::loudness(SoundRef ref) const { return find_sound(ref) ? gain(ref, -1) : 0.0f; }

const SoundParams* SoundPlayer::params(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    return s ? &s->params : nullptr;
}

float SoundPlayer::track_pan(SoundRef ref, int track) const {
    const Sound* s = find_sound(ref);
    return s && track >= 0 && track < 4 ? s->track_pan[track] : 0.0f;
}

float SoundPlayer::track_span(SoundRef ref, int track) const {
    const Sound* s = find_sound(ref);
    return s && track >= 0 && track < 4 ? s->track_span[track] : 0.0f;
}

void SoundPlayer::set_player_settings(SoundRef ref, const PlayerSettings& settings) {
    if (Sound* s = find_sound(ref)) s->player = settings;
}

float SoundPlayer::track_volume(SoundRef ref, int track) const {
    const Sound* s = find_sound(ref);
    return s && track >= 0 && track < 4 ? s->track[track].value() : 0.0f;
}

uint32_t SoundPlayer::track_mask(SoundRef ref) const {
    const Sound* s = find_sound(ref);
    return s ? s->tracks : 0;
}

}  // namespace albw_audio
