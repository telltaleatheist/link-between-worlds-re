// The 3DS's sequence file (CSEQ), read from the player's own files: the command bytes (block DATA) and the labels that name
// start points in them (block LABL). Playing the commands is sequencer.h. Layouts and what is not checked: docs/sequencer.md.
//
// Every number in a file is treated as hostile: offsets and sizes are range-checked with wrap-safe 64-bit arithmetic, counts
// are capped, and a refusal clears everything. The bytes stay in the caller's buffer.
#pragma once
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace albw_audio {

enum class SeqStatus { Ok, Truncated, BadMagic, BadBom, BadBlock, BadLabels };

class SeqFile {
public:
    // `data` must outlive the SeqFile.
    SeqStatus parse(const uint8_t* data, size_t size);
    void clear();
    bool valid() const { return code_ != nullptr; }

    // The command bytes; every offset in the commands and in the labels is into these.
    const uint8_t* code() const { return code_; }
    size_t code_size() const { return code_size_; }
    size_t label_count() const { return labels_.size(); }
    // The start offset a label names, false if there is no such label.
    bool find_label(const std::string& name, uint32_t* offset) const;
    const std::map<std::string, uint32_t>& labels() const { return labels_; }

private:
    const uint8_t* code_ = nullptr;
    size_t code_size_ = 0;
    std::map<std::string, uint32_t> labels_;
};

}  // namespace albw_audio
