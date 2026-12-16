// The 3DS's two wave containers, read from the player's own files: CWAV (a wave, one file or one entry of a CWAR wave
// archive) and CSTM (a streamed track), plus the CWAR wave archive that holds CWAVs. Both waves share one info shape (encoding,
// loop, rate, per-channel DSP-ADPCM info) and differ in where the sample bytes sit: a CWAV keeps each channel in one run, a
// CSTM interleaves fixed-size blocks per channel. The layouts, how each was checked and the dump's counts: docs/sound.md.
//
// Every number in a file is treated as hostile: offsets and sizes are range-checked with wrap-safe 64-bit arithmetic, counts are
// capped, and a refusal clears the output. Nothing here plays sound; decoding gives 16-bit samples and the mixer's own buffers.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace albw_audio {

constexpr int kWaveMaxChannels = 8;
constexpr uint32_t kWaveMaxBlocks = 1u << 22;
constexpr uint32_t kWaveMaxSamples = 1u << 30;   // one wave or stream (a day of audio at 32 kHz is 2.8 billion; the dump's longest is far less)
constexpr uint32_t kCwarMaxWaves = 1u << 16;

enum class WaveEncoding : uint8_t { Pcm8 = 0, Pcm16 = 1, DspAdpcm = 2, ImaAdpcm = 3 };

enum class WaveStatus { Ok, Truncated, BadMagic, BadBom, BadBlock, BadInfo, TooBig, UnsupportedChannels };

struct WaveAdpcm {
    int16_t coefs[16] = {};
    uint16_t pred_scale = 0;        // header byte of the first frame
    int16_t yn1 = 0, yn2 = 0;       // history at the start
    uint16_t loop_pred_scale = 0;   // the same at the loop start
    int16_t loop_yn1 = 0, loop_yn2 = 0;
};

struct WaveInfo {
    bool stream = false;            // a CSTM (block-interleaved), else a CWAV
    WaveEncoding encoding = WaveEncoding::DspAdpcm;
    bool loop = false;
    int channels = 0;
    uint32_t sample_rate = 0;
    uint32_t loop_start = 0;        // in samples
    uint32_t sample_count = 0;      // the loop end, which is the length (docs/sound.md)
    WaveAdpcm adpcm[kWaveMaxChannels];
    // CSTM block layout
    uint32_t block_count = 0, block_size = 0, block_samples = 0, last_block_size = 0, last_block_samples = 0, last_block_padded = 0;
    bool has_seek = false;          // a SEEK block is present (the per-block history table)
    uint32_t seek_entry_bytes = 0, seek_interval = 0;
    bool has_regions = false;       // a REGN block is present
    // where the bytes are (offsets into the file)
    uint64_t data_start = 0;                 // CSTM: the first sample block
    uint64_t channel_start[kWaveMaxChannels] = {};   // CWAV: each channel's run
};

// Reads a CWAV (a whole file or a slice of an archive). `info` is cleared on a refusal.
WaveStatus cwav_read(const uint8_t* file, size_t size, WaveInfo* info);
// Reads a CSTM.
WaveStatus cstm_read(const uint8_t* file, size_t size, WaveInfo* info);

// The encoded bytes of one channel from sample `from_sample` on, contiguous (a stream's blocks joined, its padding dropped).
// ADPCM needs `from_sample` on a 14-sample frame; anything else is refused. Returns false (and an empty vector) when refused.
bool wave_channel_bytes(const WaveInfo& info, const uint8_t* file, size_t size, int channel, uint32_t from_sample, std::vector<uint8_t>* out);
// How many bytes `samples` samples of this encoding take (ADPCM: whole frames, 8 bytes to 14 samples).
uint64_t wave_bytes_for(WaveEncoding e, uint64_t samples);

// The whole channel as 16-bit samples, sample_count of them (ADPCM through the mixer's decoder from the stored history; PCM8 is
// scaled to 16 bits as the DSP does). False for IMA-ADPCM or a refusal.
bool wave_decode_channel(const WaveInfo& info, const uint8_t* file, size_t size, int channel, std::vector<int16_t>* out);

// A CWAR wave archive: the offset and size of each wave (a CWAV) inside the file; a wave the archive leaves out has size 0.
struct CwarWave { uint64_t offset = 0, size = 0; };
WaveStatus cwar_read(const uint8_t* file, size_t size, std::vector<CwarWave>* waves);

}  // namespace albw_audio
