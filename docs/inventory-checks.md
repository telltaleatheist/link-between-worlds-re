# Inventory spot checks

Ten labels per rule, picked evenly through the table by hand, read against what else the binary shows for each function
(its own identifiers, its neighbors' identifiers, its callers). A hand check can only show that a label is consistent
with what is visible; it is not ground truth. The measured precision of the propagation rules is the hold-out table in
`docs/inventory.md`.

| Rule | Checked | Looked right | Doubtful |
|---|---:|---:|---|
| sdk | 10 | 10 | none: each is a service call (hid, ptm, gsp, time), a libc routine, or math, matching the neighbors |
| symbol | 10 | 9 | `Cls::updateModelFlagC9ByEvent` was labelled graphics-code only because "Model" is in its name; the rule now needs a `Model...::` class, and it moved to player by its neighbors |
| string | 10 | 10 | `EnemyShadowLinkStateArrow` is labelled enemies and sits inside Link's item code, which fits a shadow-Link enemy |
| vtable | 10 | 8 | two labels rest on only 2 and 3 other labelled members of their table |
| sandwich | 10 | 10 | all ten have both neighbors in the same subsystem; none could be confirmed by its own identifiers, since they have none |
| sandwich-wide | 10 | 10 | same, with 13 to 39 unlabelled functions between the neighbors |
| callers | 10 | 7 | three are tiny helpers with two callers each; one sits among player functions but is called only from enemy-labelled ones |

Findings that changed the rules while checking:
- The string "World" and the SE_S_ sound names are not subsystem evidence (a UI collection screen uses "World"; system sounds are played from player code), so both rules were dropped.
- A function with 20 or more callers is a shared helper; neighbors say nothing about it, so the sandwich rules skip it.
- The callers rule needs two callers: one caller was right about half the time in the hold-out test.
