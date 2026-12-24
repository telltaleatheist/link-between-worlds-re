// What Link's machine and kind 0's action ask as he stands and walks (docs/link.md, "As he stands and walks"): how fast
// he goes, which walking motion plays, what the ground does to him, his footsteps, what can hit him. What they call
// outside themselves goes through StateMachineHost, as the machine's own calls do.
#ifndef ALBW_GAME_PLAYER_LINK_WALK_H
#define ALBW_GAME_PLAYER_LINK_WALK_H

#include <cstdint>

#include "game/player/player_model.h"

namespace albw {
class Actor00725F18;

namespace player {

class HitReceiver;
class Player;
class PlayerPart604;
class StateAction;
class StateMachine;
class StateMachineHost;
class WaitAction;

// 0x00552FDC: on a floor, and either `below` is below 0 or, with +0x4CC not 0, his speed is above 0.048.
bool movingOnFloor(const PlayerPart604& moves, float below);
// 0x005531F8: whether `way` is 140 degrees or more from the way of +0x4C0, and `way` then turned to that way's
// opposite; with no such way, yes, and `way` left.
bool turnsFromEdge(StateMachineHost& host, const PlayerPart604& moves, uint32_t* way);
// 0x001DCD60: whether the two above say he jumps; `way` is the way he jumps.
int32_t jumpsOffEdge(StateMachineHost& host, Player& player, uint32_t* way, float below);

// 0x0028D7A4: how many frames a step the motion that plays moves on by.
void setRate(LinkModel::Motion& motion, float rate);
float rateOf(const LinkModel::Motion& motion);   // 0x0053EE20: that number
// 0x0053EE40: whether the motion's last step passed `frame`, going round its end too.
bool passedFrame(const LinkModel::Motion& motion, float frame);

// 0x002900EC: the walking speed, by how far the stick is pushed and what he carries.
float walkSpeed(StateMachine& machine, int32_t flat);
// 0x002D56A8: his steps with something in hand, his feet going where the stick points and his body facing as it did: a twentieth of the stick's
// way times `scale` a step, with one motion for forward and back and one for sideways, and that of his upper body while the stick is let go.
void walkAiming(StateAction& action, float scale);
// 0x002D5350: the motion of going at `speed` (standing, two walks by `seven` and 10 to run) and its rate, then the
// footsteps. With `walk` the upper body is left alone.
void walkMotion(StateAction& action, int32_t walk, int32_t seven, float speed);
// 0x002D57FC: a footstep when the motion `anim` passes one of its two step frames with him on a floor.
void stepSounds(StateAction& action, int32_t anim, float rate);

// 0x002D55E8: whether the ground takes him into another state (falling into water, swimming, sand or lava), asked then.
int32_t groundState(StateAction& action);
// 0x002D5A38: whether he is off the ground with nothing under him within 0.9, and state 7 is asked for.
int32_t dropsDown(StateAction& action);
// 0x002D5AB0: his size a twentieth of the way back to 1.
void sizeBack(StateAction& action);
// 0x005466E8: 0x2A (the sword swung) by the button 0x0054CB00 asks about, on a floor; else 0.
uint32_t swordAsked(StateAction& action, uint32_t* way, uint32_t from);

// 0x003617B0: the hit of this frame cleared, then his body (`body`) and head (`head`) tried against the world.
// Answers the receiver's +0x33F.
int32_t tryHits(StateMachineHost& host, HitReceiver& receiver, int32_t body, int32_t head);
// 0x00361910: with his shield up, the shape ahead of him tried.
int32_t tryShield(StateMachineHost& host, HitReceiver& receiver);
// 0x0052E58C: whether his shield is up and ready.
bool shieldReady(StateMachineHost& host, Player& player);
// 0x0053F5F4: the kind of the state before this one (0xFF with none yet).
uint8_t previousKind(const StateMachine& machine);

// 0x005299E4: whether he is under the actor and inside its box.
bool insideActor(StateMachineHost& host, const Actor00725F18& actor);
// 0x005530A4: whether he falls into one of the actors of kind 0, in the place of kind 10 number 0.
bool fallsIn(StateMachineHost& host, const PlayerPart604& moves);

// 0x0054682C: 6 when the actor numbered `id` (what he holds) is of kind 0x6E, in a place not of kind 7 or 0x25.
int32_t heldLook(StateAction& action, uint32_t id);
// 0x0055365C, kind 0's +0x24: where the camera looks; answers how.
uint8_t waitLooks(WaitAction& action, float out[3]);

}  // namespace player
}  // namespace albw

#endif
