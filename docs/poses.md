# How a pose becomes matrices

A model with joints (Link, an enemy, a door) is a tree: a hand hangs from an arm, the arm from the body. Its animation gives each joint
its own turn, move and scale, seen from its parent. Before the model can be drawn or culled, each joint needs its **place**: where it is
in the world. `0x004CEAF0` works those out for one model instance (`ModelInstance::placeJoints`, src/game/graphics/model_pose.cpp), and
the six functions under it for the joints (`h3dPlaceJoints`, src/game/sdk/h3d_pose.cpp).

## The instance's own place

1. **With its scale:** when bit 30 of the instance's flags (+0x164) says its matrix or scale changed, +0xB0 becomes its matrix (+0x80)
   with each axis times the scale (+0x74), and the bit is cleared.
2. **Leaned with the camera:** an instance whose +0x134 is above 0 is tipped toward the camera (next section): the turn goes to +0xE0
   and +0x104 becomes that turn times +0xB0, its position unchanged. Any other instance's +0x104 is +0xB0 as it is.
3. **Its joints**, when +0x16B says it has any. The first joint is marked as moved, so that the whole tree follows, unless bit 24 is set.
4. Bit 27 is set: the pose is made, and `0x004D033C` need not make it again this frame.

**The lean** (`0x0051E5F8`, `0x0051E8AC`). The render singleton keeps the camera's lean: an angle (+0x2B80), an axis (+0x2B68), a
direction (+0x2B74) and the whole turn as a matrix (+0x2B84). The instance's +0x134 is the share of it that it takes and +0x138 how much of that share
is left when its third axis is along +0x2B74; in between the two are mixed, and an axis the other way counts as none. A share of exactly 1
takes the matrix made already; any other makes its own from the axis and the angle, rounded down to a whole unit. Both numbers
come from the actor's profile (+0x2C and +0x30), 0 and 0.5 unless the kind of actor sets them.

## The joints

The joints are gone through once, in the file's order, where a parent comes before its children. A joint is placed when it moved
(bit 1 of its flags) or its parent was placed in this pass (bit 2). The rest keep the place they have. A joint with no parent starts from the
instance's +0x104. Two marks save work: a joint with bits 26 and 27 has no turn or move of its own, one with bits 23 and 25 a scale of 1.
A mark counts only with both its bits.

A joint's own scale is put on its axes in a second pass over all of them, last. How a scale reaches the joints below depends on the
skeleton's **kind** (byte 1 of its record):

| Kind | Original | What a joint's scale does to its children | Models on the cartridge |
|---|---|---|---|
| 0 | `0x00676BF4`, `0x00676F18` | All of it: they move apart and grow with it, and so do theirs. | 2,798, of which 626 have joints |
| 1 | `0x006772EC`, `0x006776F8` | The same, except for a child with bit 22: it moves with its parent's scale but keeps its own size (Maya calls this segment scale compensation). A squashed body can carry a head that isn't squashed. | 1,233, all with joints |
| 2 | `0x00677B90`, `0x00677FEC` | The scales are multiplied apart, down the tree (the skeleton's +0x1C), and put on each joint's own axes, so a stretched parent never skews a turned child. Bits 27 and 29 mark a joint with no scale so far. | none |

Any other kind is left as it is. A child that keeps its size under a parent placed earlier needs that parent's place without its scale, so the scale is
divided out again; a scale of 0 then gives infinities and NaNs, as on the 3DS.

**A joint can be handed to the actor.** Where the instance has an object at +0x16C, each joint with bit 4 is shown to it once its turn has come,
moved or not (the second function of each pair). The object may write another place; when it answers that it did, the joint counts as
placed, so its children follow, and its marks are dropped. Several actors find a joint by its name (`0x00564A78`), set that bit and give
themselves as the object.

## What compares it

`startup_model_pose` (tests/differential/test_model_pose.py) runs all nine functions on instances of the player's own ShadowLink, LinkDemo,
ZoraQueenBig, SagesPlaceStep and WaterFlowB1Ea, with matrices, scales and flags made up, each kind on real skeletons (kind 2 by changing the
record's byte in memory), and compares the instance's matrices and every joint's flags and place. On the original's side a write
anywhere else fails the test (tests/objects/startup_pose.py).
