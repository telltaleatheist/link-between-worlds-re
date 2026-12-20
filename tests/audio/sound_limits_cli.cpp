// nw::snd's sound player and actor player limits as ours (src/platform/audio/sound_limits.h), for
// tests/differential/test_sound_limits.py, which runs the same moves on the original in Unicorn. One sound player and
// one actor player; the commands, one a line on stdin:
//
//     flag 0|1          the sound player's +0x58
//     most N            the sound player's +0x34
//     sound I B A       sound I with base priority B (its +0x99, a byte) and ambient priority A (its +0x50)
//     pset N | padd I | pcan P      0x00407C6C, 0x00407B44, 0x00407C04
//     aset N | aadd I | acan P      0x00412868, 0x00412744, 0x00412814
//     alow                          0x004128D8
//     araw N            the actor player's limit word written, nothing shut down
//
// After each move: the answer ("r"), the sounds shut down in order ("x"), and both players' lists and counts ("s").
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "platform/audio/sound_limits.h"

namespace {

struct ActorPlayer;

struct Sound {
    int id = 0;
    uint8_t basePriority = 0;
    int32_t ambientPriority = 0;
    albw_audio::PlayerSlots<Sound>* player = nullptr;
    ActorPlayer* actorPlayer = nullptr;
};

struct ActorPlayer {
    uint32_t m00 = 0;
    uint32_t m0C = 0;
};

albw_audio::PlayerSlots<Sound> g_player;
ActorPlayer g_actor;
std::vector<Sound*> g_actorList;
std::map<int, Sound> g_sounds;
std::vector<int> g_shut;

void drop(std::vector<Sound*>& v, Sound* s) {
    for (size_t i = 0; i < v.size(); ++i)
        if (v[i] == s) {
            v.erase(v.begin() + long(i));
            return;
        }
}

// The shutdown (the sound's virtual +0x10): off both players.
void shut(Sound* s) {
    g_shut.push_back(s->id);
    if (s->player) {
        drop(s->player->sounds, s);
        drop(s->player->byPriority, s);
        s->player = nullptr;
    }
    if (s->actorPlayer) {
        drop(g_actorList, s);
        g_actor.m00 = uint32_t(g_actorList.size());
        s->actorPlayer = nullptr;
    }
}

void list(const std::vector<Sound*>& v) {
    for (Sound* s : v)
        std::printf(" %d", s->id);
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string cmd;
        long a = 0, b = 0, c = 0;
        in >> cmd >> a >> b >> c;
        if (cmd.empty())
            continue;
        if (cmd == "flag") {
            g_player.equalStays = a != 0;
            continue;
        }
        if (cmd == "most") {
            g_player.most = int32_t(a);
            continue;
        }
        if (cmd == "araw") {
            g_actor.m0C = uint32_t(a);
            continue;
        }
        if (cmd == "sound") {
            Sound& s = g_sounds[int(a)];
            s.id = int(a);
            s.basePriority = uint8_t(b);
            s.ambientPriority = int32_t(c);
            continue;
        }
        g_shut.clear();
        long r = 0;
        if (cmd == "pset")
            albw_audio::setPlayable(g_player, int32_t(a), shut);
        else if (cmd == "padd")
            r = albw_audio::playerAdd(g_player, &g_sounds[int(a)], shut);
        else if (cmd == "pcan")
            r = albw_audio::playerCanPlay(g_player, int32_t(a));
        else if (cmd == "aset")
            albw_audio::actorSetLimit(g_actor, g_actorList, int32_t(a), shut);
        else if (cmd == "aadd")
            r = albw_audio::actorAdd(g_actor, g_actorList, &g_sounds[int(a)], shut);
        else if (cmd == "acan")
            r = albw_audio::actorCanPlay(g_actor, g_actorList, int32_t(a));
        else if (cmd == "alow") {
            Sound* s = albw_audio::actorLowest(g_actorList);
            r = s ? s->id : -1;
        } else {
            std::printf("? %s\n", cmd.c_str());
            return 2;
        }
        std::printf("r %ld\nx", r);
        for (int id : g_shut)
            std::printf(" %d", id);
        std::printf("\ns %u %u %d %u |", unsigned(g_player.sounds.size()), unsigned(g_player.byPriority.size()),
                    g_player.playable, unsigned(g_actor.m00));
        list(g_player.sounds);
        std::printf(" |");
        list(g_player.byPriority);
        std::printf(" |");
        list(g_actorList);
        std::printf("\n");
    }
    return 0;
}
