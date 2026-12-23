// Our side of world_step.py's operations; a part of world_ops.cpp, inside its namespace.

using Event = albw::Object0070B728Part44;

constexpr uint32_t kStep = 0x203D0000, kMore = kStep + 0x16000;   // world_step.py's AT and MORE
constexpr uint32_t kEvents = kMore, kTold = kMore + 0x400, kListeners = kMore + 0x600, kHandlers = kMore + 0x800, kEventVt = kMore + 0x1400,
                   kUi = kMore + 0x2000, kRace = kMore + 0x2100, kActor = kMore + 0x2300, kOpen = kMore + 0x3900, kDemo = kMore + 0x3910,
                   kShadowLinks = kMore + 0x3920;
constexpr uint8_t kLeft = 0x55;

struct Act {
    std::string what;
    uint32_t event = 0;
};
struct Told final : sead::IDelegate {
    uint32_t k = 0;
    const char* slot = "";
    void invoke() override;
};
struct TestEvent {
    explicit TestEvent(uint32_t k_) : k(k_) {}
    uint32_t k;
    bool own = false;     // one that tells of each call
    std::unique_ptr<Event> event;
    Told start, end;
};
struct Heard final : sead::IDelegate1<Event*> {
    uint32_t i = 0;
    void invoke(Event* event) override;
};
struct Listener {
    explicit Listener(uint32_t i) : slot(kListeners + 0x40 * i, nullptr) { handler.i = i; }
    Heard handler;
    sead::DelegateEvent<Event*>::Slot slot;
};
struct RoomLog {
    albw::StateTimeline timeline;
    albw::StateLogA log;
    albw::StateLogLine lines[2];
};

std::map<uint32_t, std::unique_ptr<TestEvent>> gEvents;
std::map<std::string, uint32_t> gStepAnswers;
std::map<std::string, Act> gActs;
std::vector<std::unique_ptr<Listener>> gListeners;
int32_t gStepLeft;
bool gOwnCamera;
Cleared<albw::effect::EffectHolder> gFx;
Cleared<albw::display::RenderSingleton> gRender;
Cleared<albw::MsgMgr> gMessages;
Cleared<albw::Object00706E20> gActors;
Cleared<albw::StageObject> gStage;
Cleared<albw::Demo> gDemo;
Cleared<albw::BackgroundLoadThread> gLoad;
struct : albw::StreetPassMgr {
} gShadowLinks;
// Never made: only the message open is read of it.
alignas(albw::MsgMgr::Shown) unsigned char gShownBytes[sizeof(albw::MsgMgr::Shown)];
albw::MsgMgr::Shown& gShown = *reinterpret_cast<albw::MsgMgr::Shown*>(gShownBytes);
albw::Object0070FB60 gLink;
albw::Object0070FB60::Part10 gPlayer;
albw::Object0070FB60::Part2C gLinkWord;
albw::Object007142C8 gStepUi;
albw::Object0070D858 gStepRace;
albw::Actor gActor;
albw::Actor* gTable[0x10];
std::vector<std::unique_ptr<RoomLog>> gRoomLogs;
std::vector<std::unique_ptr<sead::NamedResource>> gFiles;
alignas(albw::Talk) unsigned char gOpenBytes[sizeof(albw::Talk)];
albw::Talk& gOpen = *reinterpret_cast<albw::Talk*>(gOpenBytes);   // the message open
uint8_t gFileBytes[8][0x10];

uint32_t eventAt(const Event* e) {
    if (e)
        for (const auto& [k, t] : gEvents)
            if (t->event.get() == e)
                return kEvents + 0x40 * k;
    return 0;
}

std::string eventName(const Event* e) { return e ? hex((eventAt(e) - kEvents) / 0x40) : "-"; }

void said(const std::string& line) { gLog += (gLog.empty() ? "" : " ") + line; }

Event* eventOf(const std::string& k) { return k == "none" ? nullptr : gEvents.at(uint32_t(std::stoul(k, nullptr, 16)))->event.get(); }

// A made-up call told of, and what it was given to do done.
void called(const std::string& who, const std::string& slot, const std::string& more = "") {
    Events* const o = Events::sInstance;
    said(who + "." + slot + more + ":" + hex(o ? o->m10 : 0) + eventName(o ? o->m44 : nullptr));
    const auto at = gActs.find(who + " " + slot);
    if (at == gActs.end())
        return;
    const Act& act = at->second;
    Event* const event = act.what == "ask" || act.what == "withdraw" || act.what == "forget" ? gEvents.at(act.event)->event.get() : nullptr;
    if (act.what == "none")
        o->m44 = nullptr;
    else if (act.what == "ask")
        said(o->ask(event) ? ">1" : ">0");
    else if (act.what == "withdraw")
        said(o->withdraw(event) ? ">1" : ">0");
    else if (act.what == "next")
        said(o->startNext() ? ">1" : ">0");
    else if (act.what == "forget")
        o->forget(event);
    else
        o->dropStage();
}

struct TellingEvent final : Event {
    explicit TellingEvent(uint32_t k) : who(hex(k)) {}
    void start() override { called(who, "start"); }
    void interrupted() override { called(who, "interrupted"); }
    void resumed() override { called(who, "resumed"); }
    bool step() override {
        called(who, "step");
        return gStepAnswers[who] & 1;
    }
    void end() override { called(who, "end"); }
    void withdrawn() override { called(who, "withdrawn"); }
    void forgotten() override { called(who, "forgotten"); }
    bool checkActor(const albw::Actor& actor) override {
        called(who, "actor", "," + hex(&actor == &gActor ? kActor : 0));
        return gStepAnswers[who] & 2;
    }
    std::string who;
};
void Told::invoke() { called("b" + hex(k), slot); }
void Heard::invoke(Event* event) { called("l" + hex(i), "heard", "," + eventName(event)); }

struct TestStageRoom : albw::StageRoom {
    void handler() {
        const auto& stage = *reinterpret_cast<const albw::StageObject*>(gStage.bytes);
        called("r" + hex(uint32_t(static_cast<const albw::StageRoom*>(this) - stage.rooms)), "room");
    }
};
struct TestFile final : sead::NamedResource {
    explicit TestFile(uint32_t i_) : i(i_) {}
    void letGo() override { called("f" + hex(i), "file"); }
    uint32_t i;
};

// --- what is not ported, answered ---

void stepAnswered(uint32_t at, uint32_t with) {
    if (gStepLeft == 0)
        albw::notPorted(at);
    --gStepLeft;
    said(hex(at) + "," + hex(with));
}

const albw::WorldStepParts kStepAnswers = {
    [](void* open) { stepAnswered(0x0030C78C, open == &gOpen ? kOpen : 0); },
    [](albw::Demo* demo) { stepAnswered(0x004B77C4, demo == albw::Demo::sInstance ? kDemo : 0); },
    [](albw::PlayCamera* camera) { stepAnswered(0x004ED740, a3(camera)); },
    [](albw::sound::SoundSystem* sound) { stepAnswered(0x004EA15C, a3(sound)); },
    [](albw::StreetPassMgr* mgr) { stepAnswered(0x004C6DD0, mgr == &gShadowLinks ? kShadowLinks : 0); },
    [](albw::Object007142C8* ui) { stepAnswered(0x0051C3C8, ui == &gStepUi ? kUi : 0); },
    [](albw::Object0070D858* race) { stepAnswered(0x001725D0, race ? race->singletonDisposer.objectAddress3ds : 0); },
    [](World* world) { stepAnswered(0x004EF7EC, a3(world)); },
};

// --- what is compared ---

void eventImages(BlockImage& img) {
    for (const auto& [k, t] : gEvents) {
        const Writer w = img.at(kEvents + 0x40 * k);
        clear(w, 0x30);
        w.u32(0, t->own ? kEventVt : 0x006EE328);
        w.u8(0x11, t->event->m11);
        w.u8(0x12, t->event->m12);
        w.u8(0x13, uint8_t(t->event->m13));
        w.u32(0x14, t->event->onStart ? kTold + 0x10 * k : 0);
        w.u32(0x18, t->event->onEnd ? kTold + 0x10 * k + 8 : 0);
        sound_image::listNode(img, w, 0x20, t->event->nodes[0]);
        sound_image::listNode(img, w, 0x28, t->event->nodes[1]);
    }
    for (size_t i = 0; i < gListeners.size(); ++i) {
        const Writer w = img.at(kListeners + 0x40 * uint32_t(i));
        clear(w, 0x3C);
        const auto& slot = gListeners[i]->slot;
        member(img, w.sub(0x10), slot.node, w.address());
        w.u32(0x20, slot.handler ? kHandlers + 0x10 * uint32_t(i) : 0);
        w.u8(0x38, slot.connected);
    }
}

// `f` run with what is not ported answered `left` times, then what it told, the effects' flags and the picture's.
template <class F>
void stepRun(int32_t left, std::string& answer, F f) {
    albw::effect::EffectHolder* const fx = albw::effect::EffectHolder::sInstance;
    albw::display::RenderSingleton* const render = albw::display::RenderSingleton::sInstance;
    if (fx)
        for (auto& use : fx->uses)
            use.flag = kLeft;
    if (render)
        render->m2C18[3] = kLeft;
    const albw::WorldStepParts was = albw::gWorldStepParts;
    albw::gWorldStepParts = kStepAnswers;
    if (gOwnCamera)
        albw::gWorldStepParts.stepCamera = was.stepCamera;
    gStepLeft = left;
    gLog.clear();
    f();
    albw::gWorldStepParts = was;
    std::string flags;
    if (fx)
        for (const auto& use : fx->uses)
            flags += hexBytes(&use.flag, 1);
    answer += ";" + gLog + ";" + (fx ? flags : "-") + ";" + hex(render ? render->m2C18[3] : 0);
}

bool worldStepOp(const std::string& op, const std::vector<std::string>& w, std::string& answer, std::string& blocks,
                 std::vector<const sead::Heap*>& heaps) {
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    Events* const events = Events::sInstance;
    auto shown = [&](bool whole) {
        BlockImage img;
        if (whole) {   // but for the race of ours, which only its address is asked of
            auto*& race = albw::Object0070D858::sInstance;
            auto* const was = race;
            if (race == &gStepRace)
                race = nullptr;
            pieces(img, "");
            race = was;
        }
        if (!whole && events)
            image(img, *events);
        if (!whole && World::sInstance && World::sInstance->listener.connected)   // it is in the events' list
            image(img, *World::sInstance);
        eventImages(img);
        blocks = print(img);
        heaps.push_back(courseHeap());
    };
    if (op == "woready") {
        using albw::effect::EffectHolder;
        using albw::display::RenderSingleton;
        if (!EffectHolder::sInstance)
            EffectHolder::sInstance = gFx.clear();
        if (!albw::MsgMgr::sInstance)
            albw::MsgMgr::sInstance = gMessages.clear();
        if (!RenderSingleton::sInstance)
            RenderSingleton::sInstance = gRender.clear();
        if (albw::EngineSingleton* const engine = albw::EngineSingleton::sInstance; engine && !engine->backgroundLoad)
            engine->backgroundLoad = gLoad.clear();
        gLink.m10 = &gPlayer;
        gLink.m2C = &gLinkWord;
        albw::Object0070FB60::sInstance = &gLink;
        albw::MsgMgr::sInstance->m64 = &gShown;
        albw::Object007142C8::sInstance = &gStepUi;
        gStepRace.singletonDisposer.objectAddress3ds = kRace;
        if (!albw::Object0070D858::sInstance)   // the world's own, once it is made
            albw::Object0070D858::sInstance = &gStepRace;
        if (x(0)) {
            albw::Object00706E20* const actors = gActors.clear();
            actors->slotCount = 0x10;
            actors->begin = gTable;
            albw::Object00706E20::sInstance = actors;
        }
    } else if (op == "woev") {
        const uint32_t k = x(0);
        auto t = std::make_unique<TestEvent>(k);
        t->own = w.at(1) == "t";
        t->event = t->own ? std::make_unique<TellingEvent>(k) : std::make_unique<Event>();
        t->event->m11 = uint8_t(x(2));
        t->event->m12 = uint8_t(x(3));
        t->event->m13 = int8_t(uint8_t(x(4)));
        t->start.k = t->end.k = k;
        t->start.slot = "start";
        t->end.slot = "end";
        if (!t->own) {
            t->event->onStart = x(5) & 1 ? &t->start : nullptr;
            t->event->onEnd = x(5) & 2 ? &t->end : nullptr;
        }
        gStepAnswers[hex(k)] = x(5);
        gEvents[k] = std::move(t);
    } else if (op == "woact") {
        gActs[w.at(0) + " " + w.at(1)] = {w.at(2), w.size() > 3 ? x(3) : 0};
    } else if (op == "wohear") {
        gListeners.push_back(std::make_unique<Listener>(uint32_t(gListeners.size())));
        Listener& l = *gListeners.back();
        l.slot.handler = x(0) ? &l.handler : nullptr;
        events->changed.connect(&l.slot);
    } else if (op == "woask") {
        stepRun(0, answer, [&] { answer = events->ask(eventOf(w.at(0))) ? "1" : "0"; });
        shown(false);
    } else if (op == "wowithdraw") {
        stepRun(0, answer, [&] { answer = events->withdraw(eventOf(w.at(0))) ? "1" : "0"; });
        shown(false);
    } else if (op == "woforget") {
        stepRun(0, answer, [&] { events->forget(eventOf(w.at(0))); });
        shown(false);
    } else if (op == "woleft") {
        stepRun(0, answer, [&] { events->dropStage(); });
        shown(false);
    } else if (op == "wonext") {
        stepRun(0, answer, [&] { answer = events->startNext() ? "1" : "0"; });
        shown(false);
    } else if (op == "wolast") {
        stepRun(0, answer, [&] {
            const sead::ListNode* const node = events->queues[x(0)].popBack();
            answer = "-";
            for (const auto& [k, t] : gEvents)
                if (node && node == &t->event->nodes[x(0)])
                    answer = hex(k);
        });
        shown(false);
    } else if (op == "woevents") {
        stepRun(0, answer, [&] { Events::step(events); });
        shown(false);
    } else if (op == "worun") {
        events->m44 = eventOf(w.at(0));
    } else if (op == "wocamera") {
        gOwnCamera = true;
        albw::PlayCamera::sInstance = nullptr;
    } else if (op == "wolone") {
        sead::ListNode& node = eventOf(w.at(0))->nodes[x(1)];
        node.prev = node.next = nullptr;
        events->queues[x(1)].startEnd.prev = &node;
        events->queues[x(1)].count = 1;
    } else if (op == "womay") {
        events->m10 = uint8_t(x(0));
    } else if (op == "wolink") {
        gPlayer.m2CC = x(0);
        std::fill(std::begin(gTable), std::end(gTable), nullptr);
        gTable[x(0) >> 22] = &gActor;
        gActor.m2D7 = uint8_t(x(1));
        gActor.m2E0 = x(2);
        gActor.m2CC = x(3);
        gLink.m2C = w.at(4) == "none" ? nullptr : &gLinkWord;
        gLinkWord.m00 = w.at(4) == "none" ? 0 : x(4);
    } else if (op == "wolack") {
        const std::string& n = w.at(0);
        if (n == "fx")
            albw::effect::EffectHolder::sInstance = nullptr;
        else if (n == "link")
            albw::Object0070FB60::sInstance = nullptr;
        else if (n == "player")
            gLink.m10 = nullptr;
        else if (n == "actors")
            albw::Object00706E20::sInstance = nullptr;
        else if (n == "messages")
            albw::MsgMgr::sInstance = nullptr;
        else if (n == "shown")
            albw::MsgMgr::sInstance->m64 = nullptr;
        else if (n == "render")
            albw::display::RenderSingleton::sInstance = nullptr;
        else if (n == "engine")
            albw::EngineSingleton::sInstance = nullptr;
        else if (n == "load")
            albw::EngineSingleton::sInstance->backgroundLoad = nullptr;
        else if (n == "events")
            Events::sInstance = nullptr;
        else if (n == "map")
            Map::sInstance = nullptr;
        else if (n == "pitch")
            Pitch::sInstance = nullptr;
        else if (n == "waits")
            Waits::sInstance = nullptr;
        else if (n == "world")
            World::sInstance = nullptr;
        else
            std::abort();
    } else if (op == "woset") {
        const std::string& n = w.at(0);
        const uint32_t v = x(1);
        World* const world = World::sInstance;
        albw::EngineSingleton* const engine = albw::EngineSingleton::sInstance;
        if (n == "scene")
            engine->m28 = v ? renderTask() : nullptr;
        else if (n == "load")
            engine->backgroundLoad->requestState = uint8_t(v);
        else if (n == "demo")
            albw::Demo::sInstance = v ? gDemo.clear() : nullptr;
        else if (n == "links")
            albw::StreetPassMgr::sPlay = v ? &gShadowLinks : nullptr;
        else if (n == "message")
            gShown.open = v ? &gOpen : nullptr;
        else if (n == "60")
            world->m60 = uint8_t(v);
        else if (n == "65")
            world->m65 = uint8_t(v);
        else if (n == "66")
            world->m66 = uint8_t(v);
        else if (n == "67")
            world->m67 = uint8_t(v);
        else if (n == "68")
            world->m68 = uint16_t(v);
        else
            world->m78[(x(0) - 0x78) / 4] = v;
    } else if (op == "wotime") {
        Map& map = *Map::sInstance;
        map.m7730 = x(0);
        for (size_t i = 0; 4 * i + 4 < w.size(); ++i) {
            albw::MapEntry1C& e = map.m773C[i];
            e.m04 = f(4 * i + 1);
            e.m0C = f(4 * i + 2);
            e.m10 = f(4 * i + 3);
            e.m18 = uint8_t(x(4 * i + 4));
        }
    } else if (op == "woroom") {
        using Handler = albw::StateMgr<albw::StageRoom>::Func;
        static Handler handlers[8][2];
        albw::StageObject* const stage = gStage.clear();
        stage->roomCount = int32_t(x(0));
        gRoomLogs.clear();
        for (size_t i = 0; 2 * i + 2 < w.size(); ++i) {
            gRoomLogs.push_back(std::make_unique<RoomLog>());
            RoomLog& log = *gRoomLogs.back();
            log.log.lines = log.lines;
            log.timeline.m20 = &log.log;
            log.timeline.m3B = 1;
            handlers[i][0] = nullptr;
            handlers[i][1] = w[2 * i + 1] == "n" ? nullptr : static_cast<Handler>(&TestStageRoom::handler);
            auto& state = stage->rooms[i].state;
            state.count = uint32_t(5 + i);
            state.current = 1;
            state.stateCount = 2;
            state.owner = &stage->rooms[i];
            state.execute = handlers[i];
            state.timeline = w[2 * i + 2] == "1" ? &log.timeline : nullptr;
        }
    } else if (op == "wostep" || op == "womap") {
        Map* const map = Map::sInstance;
        albw::StageObject* const stage = reinterpret_cast<albw::StageObject*>(gStage.bytes);
        if (map && !gRoomLogs.empty())
            map->stage = stage;
        stepRun(op == "wostep" && !w.empty() ? int32_t(x(0)) : INT32_MAX, answer, [&] {
            if (op == "wostep")
                World::step(World::sInstance);
            else
                Map::step(map);
        });
        if (map)
            map->stage = nullptr;
        for (size_t i = 0; i < gRoomLogs.size(); ++i) {
            uint32_t lines[6];
            for (uint32_t k = 0; k < 2; ++k) {
                const albw::StateLogLine& l = gRoomLogs[i]->lines[k];
                lines[3 * k] = l.m00;
                lines[3 * k + 1] = uint32_t(l.frame);
                lines[3 * k + 2] = l.m08;
            }
            answer += " " + hex(stage->rooms[i].state.count) + "," + hexBytes(lines, sizeof lines);
        }
        shown(true);
    } else if (op == "wofiles") {
        if (w.at(0) == "none") {
            albw::ResourceRoot::sInstance = nullptr;
            return true;
        }
        albw::ResourceRoot& root = *albw::ResourceRoot::sInstance;
        albw::ResourceSlot& slot = root.slots[x(0)];
        const std::string kinds = w.at(2) == "-" ? "" : w.at(2);
        gFiles.clear();
        for (uint32_t i = 0; i < kinds.size(); ++i) {
            std::unique_ptr<sead::NamedResource> file;
            std::memset(gFileBytes[i], 0x77, 0x10);
            if (kinds[i] == 't') {
                file = std::make_unique<TestFile>(i);
            } else if (kinds[i] == 'n') {
                file = std::make_unique<sead::NamedResource>();
            } else if (kinds[i] == 'k') {
                auto k = std::make_unique<albw::CollisionFile>();
                k->file = gFileBytes[i];
                for (uint32_t j = 0; j < 4; ++j)
                    k->offsets[j] = 0x01020304 + 0x10101010 * j + i;
                file = std::move(k);
            }
            slot.resources.ptrs[i] = file.get();
            gFiles.push_back(std::move(file));
        }
        slot.resources.ptrNum = int32_t(kinds.size());
        slot.subHeap = w.at(3) == "1" ? courseHeap() : nullptr;
        root.m1FA0 = x(1);
    } else if (op == "woempty") {
        albw::ResourceRoot* const root = albw::ResourceRoot::sInstance;
        stepRun(0, answer, [&] { albw::ResourceRoot::dropLeftStage(root); });
        std::string counts, where;
        for (const albw::ResourceSlot& s : root->slots)
            counts += (counts.empty() ? "" : ",") + hex(uint32_t(s.resources.ptrNum));
        EACH("")
            where += (where.empty() ? "" : " ") + pointers<T>();
        });
        answer += ";" + counts + ";" + hexBytes(gFileBytes, 0x10 * gFiles.size()) + ";" + where;
        heaps.push_back(courseHeap());
    } else if (op == "wounfile") {
        uint8_t bytes[0x14];
        std::memset(bytes, 0x77, sizeof bytes);
        albw::CollisionFile file;
        file.file = w.at(0) == "none" ? nullptr : bytes;
        for (size_t i = 0; file.file && i < 4; ++i)
            file.offsets[i] = x(i);
        file.letGo();
        answer = hexBytes(bytes, sizeof bytes);
    } else {
        return false;
    }
    return true;
}
