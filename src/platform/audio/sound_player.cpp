#include "sound_player.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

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
    MixerSink(SoundPlayer* sp, float scale) : sp_(sp), scale_(scale) {}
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
            sp_->mixer_->set_volume(v, scale_);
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
            sp_->mixer_->set_volume(v, scale_);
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
};

struct SoundPlayer::SeqPlay {
    SeqFile file;
    std::vector<Bank> banks;
    std::vector<const Bank*> bank_ptrs;
    SeqTables tables;
    std::unique_ptr<MixerSink> sink;
    Sequencer seq;
};

// The game's two effects on the DSP's effect buses, with the values its start-up sets (0x25B1B4): a reverb on bus 0 (5 ms early, 1200 ms
// fused, 15 ms pre-delay, coloration 0.5, damping 0.75, early gain 0.8, fused gain 0.9) and a delay on bus 1 (260 ms, feedback 0.6,
// damping 0.6, surround), both returned at 1.0 (0x3DE188).
SoundPlayer::SoundPlayer(mixer::Mixer* mixer) : mixer_(mixer) {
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
                              const CsarSound* snd) {
    const std::vector<CsarStreamTrack>* tracks = snd ? &snd->tracks : nullptr;
    if (!have_tables_) return PlayStatus::NoTables;
    if (info.encoding == WaveEncoding::ImaAdpcm) return PlayStatus::UnsupportedEncoding;
    auto asset = std::make_shared<Asset>();
    const bool adpcm = info.encoding == WaveEncoding::DspAdpcm;
    const bool aligned = !adpcm || info.loop_start % 14 == 0;
    const bool pcm_path = info.loop && !aligned;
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
    // Each channel is a voice on a track of one or two channels (game 0x41A728): the track's volume, pan and span go through the game's
    // arithmetic, then the pan curves and the mix matrix (0x414038). A stream's tracks come from its entry in the archive; a wave's one
    // track is its own channels. A stream with more than two channels and no tracks alternates its channels left and right.
    auto voice_params = [&](int c, float gains[mixer::kMixGains], VoiceFilter* flt) {
        for (int k = 0; k < mixer::kMixGains; k++) gains[k] = 0.0f;
        *flt = VoiceFilter();
        SoundTrackIn ti;
        ti.send_c = 64;   // the lowpass byte at its middle (0x40) leaves the one-pole filter open
        SoundPlayerIn pi;
        pi.pan = pan;
        if (snd) { pi.send_main_byte = snd->send_main; pi.send_byte[0] = snd->send_a; pi.send_byte[1] = snd->send_b; }
        int j = c;
        if (tracks && !tracks->empty()) {
            const CsarStreamTrack* tk = nullptr;
            for (const CsarStreamTrack& t : *tracks)
                for (size_t q = 0; q < t.channels.size(); q++)
                    if (t.channels[q] == c) { tk = &t; j = (int)q; }
            if (!tk) return;   // a channel no track holds is not played
            ti.channels = (uint8_t)tk->channels.size();
            ti.volume = tk->volume;
            ti.pan = tk->pan;
            ti.span = tk->span;
            ti.send_main = tk->send_main;
            ti.send[0] = tk->send_a;
            ti.send[1] = tk->send_b;
            ti.send_c = tk->lowpass_freq;
            ti.biquad = tk->biquad_type;
            ti.lowpass = tk->biquad_value;
        } else if (info.channels > 2) {
            gains[c % 2 == 0 ? 0 : 1] = 1.0f;
            return;
        } else {
            ti.channels = (uint8_t)info.channels;
        }
        SoundVoiceOut vo;
        game_sound_voice(ti, pi, j, &vo);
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
    };

    const uint32_t end = info.sample_count;
    const uint32_t body = info.loop ? info.loop_start : 0;
    const uint32_t head_end = !info.loop ? end : (body == 0 ? end : body);
    for (int c = 0; c < info.channels; c++) {
        const int v = mixer_->alloc_voice(priority, &SoundPlayer::on_drop, this);
        if (v < 0) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
        play.voices.push_back(v);
        mixer_->set_channels(v, 1);
        mixer_->set_rate(v, (int32_t)info.sample_rate);
        mixer_->set_pitch(v, pitch);
        mixer_->set_volume(v, volume);
        float gains[mixer::kMixGains];
        VoiceFilter flt;
        voice_params(c, gains, &flt);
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
        WaveBuffer head;
        head.data = base;
        head.length = head_end;
        head.loop = false;
        head.id = 1;
        if (f == Format::Adpcm) { head.has_context = true; head.context.pred_scale = a.pred_scale; head.context.y1 = a.yn1; head.context.y2 = a.yn2; }
        if (head_end > 0 && !mixer_->append(v, head)) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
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

PlayStatus SoundPlayer::start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch, const CsarSound* snd) {
    Playing play;
    const PlayStatus st = build(info, file, size, (float)volume / 127.0f, pitch, 0.0f, kPriority, &play, snd);
    if (st == PlayStatus::Ok) playing_.push_back(play);
    return st;
}

void SoundPlayer::run_frame() {
    for (size_t i = 0; i < seqs_.size();) {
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

PlayStatus SoundPlayer::start_sequence(const CsarSound& s) {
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
    sp->sink.reset(new MixerSink(this, (float)s.volume / 127.0f));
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
    if (!sp->seq.start(c)) return PlayStatus::BadSequence;
    seqs_.push_back(std::move(sp));
    return PlayStatus::Ok;
}

PlayStatus SoundPlayer::play_by_name(const std::string& name) {
    if (!have_) return PlayStatus::NoArchive;
    const uint32_t id = csar_.find(name);
    if (id == 0xFFFFFFFFu) return PlayStatus::UnknownName;
    if (item_type(id) != kItemSound || item_index(id) >= csar_.sounds().size()) return PlayStatus::NotASound;
    const CsarSound& s = csar_.sounds()[item_index(id)];
    if (s.kind == SoundKind::Sequence) return start_sequence(s);
    if (s.kind == SoundKind::Stream) {
        if (s.file_id >= csar_.files().size() || csar_.files()[s.file_id].kind != CsarFile::External || !ext_) return PlayStatus::MissingFile;
        std::vector<uint8_t> bytes;
        if (!ext_(ext_user_, csar_.files()[s.file_id].path, &bytes)) return PlayStatus::MissingFile;
        WaveInfo info;
        if (cstm_read(bytes.data(), bytes.size(), &info) != WaveStatus::Ok) return PlayStatus::BadFile;
        return start(info, bytes.data(), bytes.size(), s.volume, 1.0f, &s);
    }
    CsarWaveRef r;
    CsarFileView v;
    if (!csar_.resolve_wave(s, &r) || !csar_.wave_view(r, &v)) return PlayStatus::BadFile;
    WaveInfo info;
    if (cwav_read(v.data, v.size, &info) != WaveStatus::Ok) return PlayStatus::BadFile;
    return start(info, v.data, v.size, s.volume, r.pitch);
}

}  // namespace albw_audio
