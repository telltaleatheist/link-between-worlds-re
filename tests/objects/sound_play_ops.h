// Our side of sound_play_read.py's ops: a link's sounds started, stepped and stopped. Included by startup_cli.cpp
// after placed_sound_ops.h (inside that file's own namespace, so it includes nothing itself).
#ifndef ALBW_TESTS_OBJECTS_SOUND_PLAY_OPS_H
#define ALBW_TESTS_OBJECTS_SOUND_PLAY_OPS_H

namespace sound_play_ops {

inline bool gQuiet;   // after 'lk_back': what making the next link logs is dropped

namespace snd = albw::sound;

struct Owner final : albw::SoundOwner {
    albw::Actor* actor = nullptr;
    std::map<std::string, std::array<float, 12>> places;
    const float* placeOf(const char* name) override {
        gCalls.push_back("pl?" + std::string(name));
        const auto found = places.find(name);
        return found == places.end() ? nullptr : found->second.data();
    }
    snd::Entry109994* takeObject() override { return albw::takeActorSoundObject(actor); }
    void giveBack(snd::Entry109994* o) override { albw::releaseActorSoundObject(o); }
};

struct Filter final : albw::SoundFilter {
    bool refusing = false;
    static void note(const char* what, const albw::SoundFilterCall& c);
    bool refuses(const albw::SoundFilterCall& c) override {
        note("fr", c);
        return refusing;
    }
    void started(const albw::SoundFilterCall& c) override { note("fs", c); }
    void stepped(const albw::SoundFilterCall& c) override { note("ft", c); }
};

inline Owner gOwner;
inline Filter gFilter;
inline std::vector<albw::SoundLink*> gLinks;
inline float gPosition[3];
inline std::set<std::string> gNames;   // a user keeps the pointer it was made with

inline albw::Pool48& pool48() { return *albw::Object70A500::sInstance->pool48; }

inline int32_t entryIndex(const albw::PoolEntry48* e) { return e ? int32_t(e - pool48().entries) : -1; }

inline void Filter::note(const char* what, const albw::SoundFilterCall& c) {
    gCalls.push_back(std::string(what) + ":" + (c.handle ? "h," : "-,") + hex(uint32_t(entryIndex(c.entry))));
}

inline std::string soundNumber(const albw::sound::SoundHandle& h) { return soundText(h.sound); }

// All that is compared of the links made here and of the entries they have going.
inline std::string shown() {
    std::string out;
    for (std::size_t k = 0; k < gLinks.size(); ++k) {
        const albw::SoundLink& link = *gLinks[k];
        const albw::SoundCalls& calls = *link.user->file->calls;
        out += " L" + hex(k) + "=";
        for (int32_t i = 0; i < link.listCount; ++i) {
            const albw::SoundLinkList& l = link.lists[i];
            out += hex(uint32_t(l.m00 ? l.m00 - calls.slots.data() : -1)) + "," + hex(uint32_t(l.m04)) + "," +
                   hex(uint32_t(l.m08)) + ";";
        }
        out += " p=";
        for (int32_t i = 0; i < calls.slotCallCount; ++i)
            out += hex(link.played[i]);
        out += " g=";
        for (sead::ListNode* n = link.playing.startEnd.next; n != &link.playing.startEnd; n = n->next)
            out += hex(uint32_t(entryIndex(static_cast<sead::TListNode<albw::PoolEntry48>*>(n)->data))) + ".";
        out += " n=" + hex(uint32_t(link.playing.count));
    }
    for (int32_t i = 0; i < 8; ++i) {
        const albw::PoolEntry48& e = pool48().entries[i];
        if (!e.link && !e.serial)
            continue;
        std::size_t k = 0;
        while (k < gLinks.size() && gLinks[k] != e.link)
            ++k;
        out += " e" + hex(uint32_t(i)) + "=" + (e.link ? hex(k) : "-") + "," + hex(e.state) + "," + hex(e.start.mode) +
               "," + hex(e.start.m0C);
        // the records, by their places among their user's
        std::string a = "-", b = "-";
        for (const albw::SoundLink* link : gLinks) {
            const albw::SoundCalls& calls = *link->user->file->calls;
            if (e.start.a >= calls.ranges.data() && e.start.a < calls.ranges.data() + calls.ranges.size())
                a = hex(uint32_t(e.start.a - calls.ranges.data()));
            if (e.start.b >= calls.slotRanges.data() && e.start.b < calls.slotRanges.data() + calls.slotRanges.size())
                b = hex(uint32_t(e.start.b - calls.slotRanges.data()));
        }
        out += "," + a + "," + b;
        if (e.serial)   // made at least once
            out += "," + bitsText(e.volume) + "," + bitsText(e.pitch) + "," + bitsText(e.m30) + "," +
                   hex(uint32_t(e.delay)) + "," + hex(uint32_t(e.hold)) + "," + hex(e.serial);
        out += "," + slotText(e.object ? slotOf(snd::SoundSystem::sInstance->pool38->entries, e.object) : 0xFFFFFFFFu) +
               "," + soundNumber(e.handle);
    }
    out += " c=" + hex(pool48().m1C) + " s=" + hex(albw::gSoundSerial);
    return out;
}

inline bool op(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    if (op.compare(0, 3, "lk_") != 0)
        return false;
    std::stringstream in(text);
    std::string skip;
    in >> skip;
    auto number = [&] {
        unsigned long v = 0;
        in >> std::hex >> v;
        return uint32_t(v);
    };
    auto word = [&] {
        std::string w;
        in >> w;
        return w;
    };
    auto floatOf = [](uint32_t bits) {
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
    };
    answer = "-";
    if (op == "lk_new") {   // nothing kept of a case before
        gLinks.clear();
        gOwner.places.clear();
        gOwner.actor = nullptr;
        gFilter.refusing = false;
        albw::gSoundSerial = 1;
        const std::size_t kept = gCalls.size();   // made on its first use, which asks the host for the tick
        const uint64_t ticks = gTick;
        snd::defaultRandom() = sead::Random(1, 2, 3, 4);
        gCalls.resize(kept);
        gTick = ticks;
        return true;
    }
    if (op == "lk_table") {   // the world's table of actors, with actor i alone in it
        static albw::Actor* table[1];
        table[0] = gSlots[number()];
        gWorld.begin = table;
        gWorld.slotCount = 1;
        return true;
    }
    if (op == "lk_owner") {
        const uint32_t i = number();
        gOwner.actor = i == 0xFFFFFFFFu ? nullptr : gSlots[i];
        return true;
    }
    if (op == "lk_place") {
        const std::string name = word();
        std::array<float, 12>& m = gOwner.places[name];
        for (float& v : m)
            v = floatOf(number());
        return true;
    }
    if (op == "lk_move") {
        for (float& v : gPosition)
            v = floatOf(number());
        return true;
    }
    if (op == "lk_link") {
        const std::string name = word();
        albw::SoundLinkArg arg(gNames.insert(name).first->c_str(), &gOwner);
        arg.lists = int32_t(number());
        arg.b14 = uint8_t(number());
        if (number()) {
            for (float& v : gPosition)
                v = floatOf(number());
            arg.position = gPosition;
        }
        const std::size_t before = gCalls.size();
        sead::ScopedCurrentHeapSetter current(objtest::courseHeap());
        albw::SoundLink* const link = albw::makeSoundLink(pool48(), arg, objtest::courseHeap());
        link->setUp(objtest::courseHeap());
        gLinks.push_back(link);
        if (gQuiet)
            gCalls.resize(before);
        gQuiet = false;
    } else if (op == "lk_play") {
        albw::SoundLink* const link = gLinks[number()];
        const std::string name = word();
        const int32_t frame = int32_t(number());
        albw::playLinkSounds(link, name == "-" ? "" : name.c_str(), frame, int32_t(number()));
    } else if (op == "lk_set") {
        albw::SoundLink* const link = gLinks[number()];
        link->m1C = int32_t(number());
        link->m20 = int32_t(number());
    } else if (op == "lk_frame") {
        albw::SoundLink* const link = gLinks[number()];
        const uint32_t list = number();
        link->lists[list].m04 = int32_t(number());
    } else if (op == "lk_fill") {
        static snd::RangeEntry call;
        static snd::RangeEntryB slot;
        snd::RangePair start;
        start.a = number() ? &call : nullptr;
        start.b = number() ? &slot : nullptr;
        start.m0C = 0x333;
        start.mode = 0x44;
        albw::fillLinkStart(start, 0x111, 0x222);
        answer = hex(start.m0C) + "," + hex(start.mode);
        return true;
    } else if (op == "lk_add" || op == "lk_hold") {
        albw::SoundLink& link = *gLinks[number()];
        snd::RangePair start;
        start.m0C = 0xFFFFFFFFu;
        if (op == "lk_add")
            albw::addLinkSound(link, start);
        else
            albw::holdLinkSound(link, start);
    } else if (op == "lk_giveback") {
        albw::releaseActorSoundObject(nullptr);
    } else if (op == "lk_keep" || op == "lk_back") {   // the sound world's library, about lnaudio
        static snd::SoundLibrary* library;
        if (op == "lk_keep")
            library = &snd::soundLibrary();
        else
            snd::setSoundLibrary(library);
        gQuiet = true;
    } else if (op == "lk_named") {
        albw::SoundLink& link = *gLinks[number()];
        const std::string name = word();
        albw::playLinkSoundOf(link, name.c_str());
    } else if (op == "lk_nolink") {
        albw::playLinkSounds(nullptr, "Wait", 0, 0);
    } else if (op == "lk_step") {
        albw::stepLinkSounds(gLinks[number()]);
    } else if (op == "lk_end") {
        gLinks[number()]->letGo();
        gLinks.clear();
    } else if (op == "lk_filter") {
        const uint32_t v = number();
        gFilter.refusing = v == 1;
        pool48().m24 = v == 0xFFFFFFFFu ? nullptr : &gFilter;
    } else if (op == "lk_serial") {
        albw::gSoundSerial = number();
    } else if (op == "lk_cursor") {
        pool48().m1C = number();
    } else if (op == "lk_count") {
        pool48().count = int32_t(number());
    } else if (op == "lk_entry") {   // an entry's field written
        albw::PoolEntry48& e = pool48().entries[number()];
        const std::string field = word();
        const uint32_t v = number();
        if (field == "state")
            e.state = uint8_t(v);
        else if (field == "delay")
            e.delay = int32_t(v);
        else if (field == "hold")
            e.hold = int32_t(v);
        else if (field == "mode")
            e.start.mode = uint8_t(v);
        else if (field == "part") {
            gTakenPart = e.object->part;
            e.object->part = nullptr;
        }
        else if (field == "object")
            e.object = nullptr;
        else if (field == "call")
            e.start.a = &gLinks[0]->user->file->calls->ranges[v];
        else if (field == "taken")
            e.link = v ? gLinks[0] : nullptr;
        else if (field == "sound")   // its handle's sound gone
            e.handle.sound = nullptr;
    } else {
        return false;
    }
    answer = shown();
    blocks = soundCmdAfter();
    return true;
}

}  // namespace sound_play_ops

#endif
