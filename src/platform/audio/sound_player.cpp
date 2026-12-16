#include "sound_player.h"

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

PlayStatus SoundPlayer::start(const WaveInfo& info, const uint8_t* file, size_t size, uint8_t volume, float pitch) {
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

    const uint32_t end = info.sample_count;
    const uint32_t body = info.loop ? info.loop_start : 0;
    const uint32_t head_end = !info.loop ? end : (body == 0 ? end : body);
    for (int c = 0; c < info.channels; c++) {
        const int v = mixer_->alloc_voice(kPriority, &SoundPlayer::on_drop, this);
        if (v < 0) { for (int u : play.voices) mixer_->free_voice(u); return PlayStatus::NoVoice; }
        play.voices.push_back(v);
        mixer_->set_channels(v, 1);
        mixer_->set_rate(v, (int32_t)info.sample_rate);
        mixer_->set_pitch(v, pitch);
        mixer_->set_volume(v, (float)volume / 127.0f);
        float gains[mixer::kMixGains] = {};
        if (info.channels == 1) gains[0] = gains[1] = 1.0f;
        else gains[c % 2] = 1.0f;
        mixer_->set_mix(v, gains);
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
    playing_.push_back(play);
    return PlayStatus::Ok;
}

PlayStatus SoundPlayer::play_by_name(const std::string& name) {
    if (!have_) return PlayStatus::NoArchive;
    const uint32_t id = csar_.find(name);
    if (id == 0xFFFFFFFFu) return PlayStatus::UnknownName;
    if (item_type(id) != kItemSound || item_index(id) >= csar_.sounds().size()) return PlayStatus::NotASound;
    const CsarSound& s = csar_.sounds()[item_index(id)];
    if (s.kind == SoundKind::Sequence) return PlayStatus::SequenceNotPlayed;
    if (s.kind == SoundKind::Stream) {
        if (s.file_id >= csar_.files().size() || csar_.files()[s.file_id].kind != CsarFile::External || !ext_) return PlayStatus::MissingFile;
        std::vector<uint8_t> bytes;
        if (!ext_(ext_user_, csar_.files()[s.file_id].path, &bytes)) return PlayStatus::MissingFile;
        WaveInfo info;
        if (cstm_read(bytes.data(), bytes.size(), &info) != WaveStatus::Ok) return PlayStatus::BadFile;
        return start(info, bytes.data(), bytes.size(), s.volume, 1.0f);
    }
    CsarWaveRef r;
    CsarFileView v;
    if (!csar_.resolve_wave(s, &r) || !csar_.wave_view(r, &v)) return PlayStatus::BadFile;
    WaveInfo info;
    if (cwav_read(v.data, v.size, &info) != WaveStatus::Ok) return PlayStatus::BadFile;
    return start(info, v.data, v.size, s.volume, r.pitch);
}

}  // namespace albw_audio
