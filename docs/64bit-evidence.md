# The 64-bit evidence

Facts for ALBW-22 (how 32-bit pointers work on a 64-bit PC). Nothing here chooses; everything here was counted or read.
Counted on the native build of main at 7c7d6260 (clang, 64-bit, upstream's matched sources),
by `tools/pointer_evidence.py`. "Examples" give the address of the function (the file's leading eight hex digits), the
file's base name and line, and the line's text.

## How it was counted, and what the counts cannot say

- **Errors:** the 552 sources that fail the native build were compiled again with `-ferror-limit=0` (the build stops at
  20 per file). 506 of them stop on `cast to smaller integer type` (a pointer made into a 32-bit integer): **1,183
  errors**, 89 % of them in `src/work8/lead/matched_1020` (1,050). 30 more stop on a struct size check (section 3). The
  other 16 failures are not about pointers.
- **Warnings:** one full build's log: **9,461 `-Wint-to-pointer-cast` warnings in 1,309 files** (the story said about
  9,400 in 1,365; the build has changed since). They are an integer made into a pointer, which on 64-bit loses the high
  half only if the integer was already truncated; the warning says the code relies on the integer holding the address.
- **The pattern is read from the source text of the line**, not from types: "address of a game global" means the cast
  operand is named `data_`, `bss_`, `ro_`, `G_` or `DAT_` plus an address; "a pointer held in a variable" is everything
  else clang says is a pointer. A line the rules do not recognize is "other". The tool prints the same counts again from
  the same logs.
- **Not checked:** which game struct a stored field belongs to (the matched sources keep the offset, not the struct
  name), so the number of distinct struct fields below is a count of distinct byte offsets and `->member` names seen on
  the left of the assignment, not of structs.

## 1. Pointers stored in 32-bit integers (1,183 errors, 506 files)

By what is cast:

| What is cast | Errors | Files |
|---|---:|---:|
| the address of a game global (`data_`, `bss_`, `ro_`, `G_`) | 574 | 264 |
| a pointer held in a variable, argument or field | 197 | 114 |
| the address of a local (stack) | 155 | 91 |
| a base pointer used for a field offset (`this`, `param_N`, plus a constant) | 126 | 53 |
| the address of a function | 48 | 28 |
| a pointer in offset arithmetic (container-of: pointer minus a member offset) | 45 | 23 |
| the address of a string literal | 37 | 27 |
| the thread-local block (TLS register) | 1 | 1 |

By where it goes:

| Where it goes | Errors | Files |
|---|---:|---:|
| assigned to a local | 397 | 230 |
| stored into memory (a struct field, table or buffer) | 307 | 178 |
| passed to a call | 252 | 155 |
| other (a deref of the cast, a macro) | 121 | 50 |
| integer math or compared | 59 | 42 |
| returned | 43 | 21 |
| compile-time size or offset check | 4 | 1 |

Against the story's six patterns: a pointer stored in a u32 field of a game struct and put into a table = "stored into
memory", 307 (178 files); a pointer in a u32 local or argument = "assigned to a local" plus "passed to a call", 649; a
pointer compared or hashed as an integer = "integer math or compared", 59 (42 files), the smallest group; the TLS
register: 1 error (the other TLS reads compile, because the build's launcher rewrites the register read to `albw_tls()`;
by text, 1 source uses the coprocessor read directly and 6 call `getTls`); fixed 3DS addresses: section 5.
Distinct places the 307 stores write: 21 distinct byte offsets and 13 distinct `->member` names where the left side
shows one; the 42 stores at offset `0x1fc` are the most repeated (one struct, many functions). The rest write through
a plain pointer (`*(u32*)p = ...`) with no offset on the line.

Every cell, with three examples from three different files:

| What is cast | Where it goes | Errors | Files | Three examples (address, file, line, text) |
|---|---|---:|---:|---|
| address of a game global (data_/bss_/ro_) | assigned to a local | 230 | 136 | `-` a_named.cpp:9 `u32 v = (u32)ro_006E5BB4;`<br>`003A1098` 003A1098.cpp:9 `u32 v = (u32)ro_006E8178;`<br>`002E04C8` func_002E04C8.c:189 `iVar2 = ((int)G_006DD9D8) + 0x54; __schedule_barrier();` |
| address of a game global (data_/bss_/ro_) | stored into memory (a struct field, table or buffer) | 219 | 130 | `-` f_3C9420.cpp:9 `*(u32*)p = (u32)ro_006EFAFC;`<br>`00557B10` 00557B10.c:27 `*obj = ((u32)G_006F6314);`<br>`003DB894` func_003DB894.c:34 `param_1->mf = *(u8 *)(((int)G_007A19F0) + 0x19);` |
| address of a game global (data_/bss_/ro_) | passed to a call | 82 | 53 | `0015FC0C` func_0015FC0C.c:25 `FUN_0052fd7c(*((int *)G_00706E20) + 0x3dbbc,((int)G_001207F4),0);`<br>`00100C94` 00100C94_replace_pragma1126.c:216 `FUN_00101788(((undefined4)G_00100EC4),0);`<br>`0012E7EC` 0012E7EC_replace_pragma1126.c:199 `FUN_003ef0f8(param_3,param_2,iVar1,iVar2,((undefined4)G_007A9260));` |
| address of a game global (data_/bss_/ro_) | other | 27 | 17 | `001026D8` 001026D8_replace_pragma1126.c:64 `*(unsigned char *)((char *)((unsigned)data_007149D0)) = k2;`<br>`0028D580` 0028D580_replace_pragma1126.c:268 `(*(char *)(((int)G_0070FC30) + param_2 * 0x18 + 8) != '\0')) {`<br>`002906B8` 002906B8_replace_pragma1126.c:193 `((*(uint *)(((int)G_007111A8) + *(short *)(param_1 + 0x42) * 0x10 + 4) & 0x100) == 0)) {` |
| address of a game global (data_/bss_/ro_) | integer math or compared | 14 | 11 | `001026D8` 001026D8_replace_pragma1126.c:16 `if (*(unsigned char *)((char *)((unsigned)data_007149D0)) == 0) {`<br>`0029029C` 0029029C_replace_pragma1126.c:183 `if (*(char *)(((int)G_007111A8) + *(short *)(param_1 + 0x42) * 0x10) == '\x15') {`<br>`002918E0` 002918E0_replace_pragma1126.c:186 `if (*(char *)(((int)G_007111A8) + *(short *)(param_1 + 0x42) * 0x10) != '\x03') {` |
| address of a game global (data_/bss_/ro_) | returned | 2 | 2 | `00301778` 00301778_replace_pragma1126.cpp:32 `return (func_0014DBF4(a0, SafeString_006F5980((const char *)((unsigned)ro_0069E8C0)), a1 +`<br>`006087D0` 006087D0.cpp:31 `return (unsigned)ro_006E2960;` |
| a pointer held in a variable, argument or field | assigned to a local | 61 | 45 | `004143C0` func_004143C0.cpp:15 `m23 = (unsigned char)(unsigned int)a1;`<br>`004145F8` func_004145F8.cpp:23 `int fn = (int)o->mC;`<br>`00560DF0` func_00560DF0.cpp:26 `s32 r = func_0010FBAC(key, data[mid] + (u32)self->m0);` |
| a pointer held in a variable, argument or field | stored into memory (a struct field, table or buffer) | 57 | 38 | `001D8F9C` func_001D8F9C.cpp:38 `Actor* b = data_00706E20->mActorMgr.find((u32)m438);`<br>`0011EDA4` func_0011EDA4.cpp:11 `*(u32*)p = (u32)a0;`<br>`0011EE2C` func_0011EE2C.cpp:11 `*(u32*)p = (u32)a0;` |
| a pointer held in a variable, argument or field | passed to a call | 26 | 19 | `0029767C` func_0029767C.cpp:11 `func_0010F1DC(d, *(u32*)(d + 0xc) + (u32)v);`<br>`0040EAA4` func_0040EAA4.cpp:16 `func_svc23((int)self->m0);`<br>`0040E860` func_0040E860.c:20 `FUN_0010c0c0((int)p);` |
| a pointer held in a variable, argument or field | integer math or compared | 23 | 16 | `-` f_3A0BBC.cpp:7 `if (a1 != (u32)r4) {`<br>`-` f_3B923C.cpp:13 `*(u16*)(0xaf4 + (u32)r2) = 0;`<br>`004A3AC4` func_004A3AC4.cpp:14 `((ListNodeA3AC4*)((char*)a->m10 + (int)p))->erase_();` |
| a pointer held in a variable, argument or field | other | 14 | 6 | `00112364` 00112364_replace_pragma1126.c:9 `*(unsigned *)((char *)(unsigned)a2) = (unsigned)a1;`<br>`002615BC` 002615BC.cpp:40 `void* tail = reinterpret_cast<void*>(reinterpret_cast<Size>(block) + sizeof(Service_006D71`<br>`00270B6C` 00270B6C.cpp:51 `storage, (u32)selected);` |
| a pointer held in a variable, argument or field | returned | 12 | 4 | `-` sead_container.h:139 `return robustIterator(static_cast<T*>((void*)((u32)n - mOffset)), mOffset);`<br>`001663BC` 001663BC.cpp:39 `return (unsigned)t;`<br>`00352908` 00352908_replace_pragma1126.c:12 `return (unsigned)a0;` |
| a pointer held in a variable, argument or field | compile-time size or offset check | 4 | 1 | `0049546C` 0049546C_replace_drafter_1211.cpp:103 `typedef char NameOffset[NODE_OFFSET(name) == 0x28 ? 1 : -1];` |
| address of a local (stack) | passed to a call | 98 | 65 | `00135BA0` 00135BA0_replace_pragma1126.cpp:14 `template <class T> static inline unsigned G7_ref(const T& t) { return (unsigned)&t; }`<br>`0013F614` 0013F614_replace_pragma1126.c:43 `func_004EDAD0(*(unsigned *)((char *)t9), (unsigned)&lv[0]);`<br>`001512B4` 001512B4_replace_flags_1128.c:9 `func_00115C54((unsigned)&lv[0], a1, a0 + 4);` |
| address of a local (stack) | assigned to a local | 56 | 42 | `00138FE8` 00138FE8_replace_pragma1126.c:28 `t14 = (unsigned)&lv[0];`<br>`001577F8` 001577F8_replace_pragma1126.c:17 `t6 = func_0058E2B8((unsigned)&lv[0], t5, t1);`<br>`0016C3C8` 0016C3C8_replace_pragma1126.c:21 `t9 = func_0016C0FC(a0, (unsigned)&lv[4], (unsigned)&lv[0], a1);` |
| address of a local (stack) | stored into memory (a struct field, table or buffer) | 1 | 1 | `004A693C` 004A693C.c:55 `d->mc = (u32)&r->m8[d->m8];` |
| a base pointer used for a field offset (this, param_N) | other | 60 | 20 | `-` f_3870E0_nw.cpp:5 `*(u16*)((u32)self + 0x136) = 0;`<br>`-` f_38715C_fpic.cpp:11 `*(u16*)((u32)self + 0x13a) = a1;`<br>`001AE638` 001AE638_replace_pragma1126.c:191 `*(undefined1 *)((int)param_1 + 0x9e1) = 1;` |
| a base pointer used for a field offset (this, param_N) | passed to a call | 24 | 21 | `002C3B08` 002C3B08_replace_arity2.cpp:20 `func_0010F1F8((void*)(offset + (unsigned)this));`<br>`0031C00C` 0031C00C.cpp:57 `func_0012DEC8(data_0070B800, ((S31C00C*)(unsigned)this)->m2C, b);`<br>`00388028` 00388028_replace_arity2.cpp:20 `func_0010F1F8((void*)(offset + (unsigned)this));` |
| a base pointer used for a field offset (this, param_N) | assigned to a local | 19 | 10 | `001AE638` 001AE638_replace_pragma1126.c:187 `p = (unsigned char *)((int)param_1 + 0x900);`<br>`001B6B38` 001B6B38_replace_pragma1126.c:13 `undefined4 uVar1; int state=*(signed char *)((int)param_1 + 0xe);`<br>`001B6C2C` 001B6C2C_replace_pragma1126.c:186 `cVar1 = *(signed char *)((int)param_1 + 0xe);` |
| a base pointer used for a field offset (this, param_N) | integer math or compared | 18 | 12 | `001B6B38` 001B6B38_replace_pragma1126.c:16 `if (*(char *)((int)param_1 + 0xd) != '\x04') {`<br>`00230A08` 00230A08_replace_pragma1126.c:206 `if (*(char *)((int)param_1 + 0x131) != '\0') {`<br>`0028D580` 0028D580_replace_pragma1126.c:267 `if ((*(short *)((int)param_1 + 0x16) == param_2) &&` |
| a base pointer used for a field offset (this, param_N) | stored into memory (a struct field, table or buffer) | 5 | 3 | `-` f_3D25C8.cpp:8 `a0[2] = (u32)(p + 1);`<br>`003DCAB0` 003DCAB0.cpp:22 `buf[1] = (u32)(p + 0x280);`<br>`00609A68` 00609A68.cpp:55 `Obj4* obj = func_0054D964((unsigned)this, 0);` |
| address of a function | assigned to a local | 26 | 17 | `00104368` 00104368.c:12 `int loc0 = ((int)&G_007158B0);`<br>`0016B8DC` 0016B8DC.c:18 `(loc1 = (*(int *)(((*(int *)(((int)&G_0070BB18))) + 3956))));`<br>`0016E95C` 0016E95C.c:16 `(loc1 = (*(signed char *)(((*(int *)(((int)&G_00709DF8))) + 24))));` |
| address of a function | passed to a call | 8 | 5 | `00300C6C` 00300C6C_replace_flags_1128.c:11 `func_00100950(t1, (unsigned)func_0049125C, 0x4C, 2);`<br>`004B948C` 004B948C_replace_pragma1126.c:40 `func_0049F434(t16, t15, (unsigned)func_002C0028);`<br>`004B9660` 004B9660_replace_spell_1128.c:12 `func_0049F434(a0 + 0x58, *(unsigned *)((char *)a0 + 0x64), (unsigned)func_002C0028);` |
| address of a function | stored into memory (a struct field, table or buffer) | 6 | 6 | `-` f_0019ACC8.cpp:35 `t->mA78 = (u32)func_0010CEE0(r, arg, 0x1000);`<br>`0010B880` 0010B880.c:15 `(*(int *)(loc1) = (((int)&G_006F6D20) + 8));`<br>`0031E28C` 0031E28C_replace_arfix_1209.c:12 `(*(int *)(p0) = (((int)&G_006E0728) + 8));` |
| address of a function | integer math or compared | 4 | 3 | `0016B8DC` 0016B8DC.c:33 `if (((*(unsigned char *)(((*(int *)(((int)&G_00709DF8))) + 24))) != 17))`<br>`002587A8` 002587A8.c:16 `if (a >= b && a > (u32)r) func_0010CF7C(self + 0x14, 0);`<br>`0058A378` 0058A378_replace_arfix_1209.c:13 `if ((((*(int *)((((int)&G_0070A570) + 24))) & 1) != 0))` |
| address of a function | other | 3 | 1 | `0056C6A8` func_0056C6A8.c:42 `*(undefined1 *)((int)param_2 + 10) = FUN_0056a4d0(uVar2);` |
| address of a function | returned | 1 | 1 | `0058A378` 0058A378_replace_arfix_1209.c:31 `return ((int)&G_007368C8);` |
| a pointer in offset arithmetic (container-of) | returned | 28 | 14 | `0019A2EC` 0019A2EC.cpp:14 `return reinterpret_cast<Sound*>(reinterpret_cast<unsigned>(link) - offset);`<br>`0019A414` 0019A414.cpp:15 `return reinterpret_cast<Sound*>(reinterpret_cast<unsigned>(link) - offset);`<br>`0019A6DC` 0019A6DC.cpp:15 `return reinterpret_cast<Sound*>(reinterpret_cast<unsigned>(link) - offset);` |
| a pointer in offset arithmetic (container-of) | other | 17 | 9 | `0010D5C8` 0010D5C8.cpp:25 `void* disposerStorage = reinterpret_cast<void*>(reinterpret_cast<unsigned>(state) + sizeof`<br>`001508C0` 001508C0.cpp:43 `func_0019A4C4(group, reinterpret_cast<unsigned>(&groupConfig));`<br>`00150A20` 00150A20.cpp:11 `: object(reinterpret_cast<Item*>(reinterpret_cast<unsigned>(node) - off)), offset(off) {}` |
| address of a string literal | stored into memory (a struct field, table or buffer) | 18 | 10 | `00138FE8` 00138FE8_replace_pragma1126.c:27 `*(unsigned *)((char *)&lv[1]) = (unsigned)"SE_IceCube_MELT";`<br>`001AD084` 001AD084_replace_pragma1126.c:26 `*(unsigned *)((char *)&lv[1]) = (unsigned)"SE_Poe_LAUGH_FLY";`<br>`001B044C` 001B044C_replace_pragma1126.c:24 `*(unsigned *)((char *)&lv[25]) = (unsigned)"SE_Soldier_DASH";` |
| address of a string literal | passed to a call | 14 | 13 | `00135BA0` 00135BA0_replace_pragma1126.cpp:18 `func_001507D8(a0, (unsigned)G7_ref(G7_006F5980_lv_vp((unsigned)"SE_Barrier_EXIST")), 0);`<br>`0023F9EC` 0023F9EC_replace_pragma1126.cpp:35 `func_004EA104(*(unsigned *)((char *)data_00711F50), (unsigned)G7_ref(G7_006F5980_lv_vp((un`<br>`002402C4` 002402C4_replace_pragma1126.cpp:43 `func_004EA104(*(unsigned *)((char *)data_00711F50), (unsigned)G7_ref(G7_006F5980_lv_vp((un` |
| address of a string literal | assigned to a local | 5 | 4 | `004A08BC` 004A08BC_replace_pragma1126.c:14 `t1 = func_0048D088(a0, a1, (unsigned)"AudioTask");`<br>`004EC690` 004EC690_replace_pragma1126.c:26 `t10 = *(unsigned char *)((char *)a0 + 0x7C) != 0 ? (unsigned)"SE_S_TALK_START" : (unsigned`<br>`005229E8` 005229E8_replace_pragma1126.c:13 `t5 = (unsigned)"";` |
| the thread-local block (TLS register) | stored into memory (a struct field, table or buffer) | 1 | 1 | `001013F8` 001013F8.cpp:3 `void func_001013F8() { data_0071611C[1] = (u32)getTls(); }` |

| Integer used as a pointer | Warnings | Files | Three examples |
|---|---:|---:|---|
| an integer variable plus a byte offset: a field of the struct it points to | 7309 | 1151 | `001015FC` 001015FC_replace_pragma1126.c:16 `*(unsigned *)((char *)a0 + 0xC) = a1;`<br>`-` ipc.h:7 `return (u32*)(tls + 0x80);`<br>`001026D8` 001026D8_replace_pragma1126.c:27 `t5 = *(unsigned *)((char *)a0 + 8);` |
| an integer variable used as a pointer (no offset) | 1571 | 621 | `00100C94` 00100C94_replace_pragma1126.c:227 `FUN_00101bc8((undefined1 *)*((undefined4 *)G_00711DE8));`<br>`00100C38` func_00100C38.cpp:11 `if (func_0010179C((void*)a)) return 0;`<br>`001015FC` 001015FC_replace_pragma1126.c:28 `*(unsigned *)((char *)*(unsigned *)((char *)t3) + 4) = t4;` |
| a pointer read back from an integer field of a struct | 413 | 141 | `0010A574` 0010A574_replace_pragma1126.c:193 `puVar4 = *(uint **)(param_1 + 0); __memory_changed();`<br>`0010A644` 0010A644_replace_pragma1126.c:193 `puVar4 = *(uint **)(param_1 + 4); __memory_changed();`<br>`0010DBBC` 0010DBBC_replace_pragma1126.c:196 `(**(code **)(*param_2 + 8))(param_2);` |
| a call through a function address held in an integer | 91 | 56 | `0010E15C` func_0010E15C.cpp:19 `return ((u32(*)(u32))fn)(0);`<br>`001522C0` 001522C0_replace_pragma1126.c:38 `return ((unsigned (*)(unsigned, unsigned))t14)(t12, t14);`<br>`0017AB94` 0017AB94.cpp:35 `((unsigned (*)(unsigned, unsigned, unsigned))t11)(a0, 3, (-1));` |
| other | 77 | 52 | `0010EE50` 0010EE50_replace_pragma1126.c:190 `scopeLock(&iVar1,(int*)(FUN_00580850()+4));`<br>`0011E898` 0011E898.c:33 `iVar2 = FUN_0011f198(sb, *(undefined4 *)*piVar7);`<br>`0011EBA8` 0011EBA8_replace_pragma1126.c:35 `iVar2 = FUN_0011f198(param_2,*(undefined4 *)*piVar7);` |


## 2. Integers used as pointers (9,461 warnings, 1,309 files)

The lines the warning points at, by what they are for (from the text of the line; 77 are "other"):

- **An integer variable plus a byte offset, used as a pointer to a field** (`*(unsigned *)((char *)a0 + 0x1EC)`,
  `*(short *)(param_1 + 0x9f4)`): the decompilers' way to write field access when the struct is not declared. 7,309
  warnings in 1,151 files, 77 %. The integer is the object's address held in a 32-bit variable, parameter or register
  stand-in.
- **An integer variable used as a pointer with no offset**: 1,571 in 621 files.
- **A pointer read back from an integer field of a struct** (`*(int **)(param_1 + 0x30)`, a pointer stored as `int`
  and used again): 413 in 141 files.
- **A call through a function address held in an integer**: 91 in 56 files.
- Other: 77 in 52 files.

The lines reached most often. The story expected shared headers to dominate; they do not. By how many compiles reach a
header line, the only header with more than one is `src/work8/m0/ipc.h` (lines 7 and 11, 57 compiles each: the IPC
buffer helpers). The next header lines (`sead_container.h`, 121 to 139) are reached once each. Counting any line by the
number of diagnostics it gives, the top is also ipc.h (57 each), then single sources with 6 or 7 (`0028F15C` line 186
with 7, `0017E91C` line 11 and `func_0024F0D4` line 30 with 6). The warnings come from the sources themselves, not
from shared code.

## 3. Struct size checks (30 files)

Thirty sources compile a check that a struct is the 3DS's size, or place a member at the 3DS's offset by subtracting
`sizeof` of an earlier member; the 64-bit `sizeof` is bigger, the padding array size goes negative or the check
fails: `array is too large` or `negative size`. By the type whose `sizeof` is used (3DS size where the source states
it, pointer members as the source declares them):

| Type | Files | 3DS size (from the source) | Pointer members seen |
|---|---:|---|---|
| `StateMgr<Owner>` (`weak2tmpl/units/sm.h`; four instantiations) | 18 | 0x24 (added from the members: a counter, four bytes, a count, then six pointers) | `elems`, `timeline`, `owner`, `enter`, `execute`, `exit` (6) |
| `NpcExecState30` | 3 | 0x24 (added the same way) | `names`, `timeline`, `owner`, `enter`, `exec`, `exit` (6) |
| `StateMachine` | 1 | not read | `timeline`, `owner`, `enter`, `execute`, `exit` (5) |
| `ComponentStateMachine` | 1 | not read | the same five |
| `Togegoma` (`CheckActorSize` = 0x758) | 5 | 0x758 | many: `hit`, `group604`, `pose`, `shape60c`, `group610`, `shape614`... (8 listed by the first pass, not all counted) |
| `WoodGirl` (`CheckWoodGirlSize` = 0xA10) | 1 | 0xA10 | it has virtual functions, so at least the vtable pointer; the member list was not read |
| `Node` (`NodeSize` = 0x50) | 1 | 0x50 | not read |

Not checked: the 3DS size of `StateMgr` was computed by adding the members' sizes, not read from a table in the
binary. Which of the 30 sources would pass if the pointer members were 4 bytes: not checked.

## 4. What the game's loaders do with file data

Format magics searched in `code.bin`: `SARC` (found, loader at `00493408`), `BCH\0` (`003FCCF8`), `FLIM` (`003FD738`),
`FLYT` (`00404664`), `CFNT`/`FFNT` (`00420F0C`), `CSAR` (`004135B4`), `CWAV` (`00410790`), `CBNK` (`00410690`). `Yaz0`
(the `.szs` compression) is not a literal in the code (0 hits), so the decompression is done elsewhere or by the
system; the game's file names include `ActorCommon.szs`, `*.bch`, `*.bflim` and `Layout/*.ctpk`. `BYML`/`BYAML`
magics: no hit for the usual spellings; not checked further. All seven loaders are unmatched upstream, so the evidence
is Ghidra's decompile (headless, read-only; the decompile is not kept in the repository).

- **SARC (`00493408`)** keeps offsets in the file and computes pointers once, into the loader object: it checks
  the `SARC` tag, byte order mark, header size 0x14 and version 0x100, then the `SFAT` tag (node count at +6, below
  0x4000) and `SFNT`, and stores the pointers `base+0x14`, node table, name table and data start at offsets 0x28 to
  0x3c of the loader's own object. Nothing is written into the archive's bytes. Entries are looked up by offset.
- **BCH (`003FCCF8` and `003FC8DC`)** rewrites the file image in place. The header's bit 1 (`+0x40 & 2`) means "already
  prepared"; the loader refuses a buffer that has it, runs the preparation, then sets it. The preparation, per
  material or shader entry, builds GPU command buffers and stores 32-bit values into the file's own entry words
  (`entry[2..7]`: an address, a word count, further buffers), adjusting the address by the difference between the
  buffer's address and a physical base (`(entry[2] - a & ~3) + b`). It also allocates 0x104-byte uniform-name blocks and
  registers names (`TexMtx0..2`, `TexTran`, `TexcMap`, `MatAmbi`, `MatDiff`). So the BCH image holds 32-bit addresses
  after loading that were not in the file.
- **FLIM (`003FD738`)** reads the footer (the last four bytes give an offset back to the `FLIM` header), checks the tag
  and format fields, then fills the loader's own descriptor (`param_1[1]`, `[3]`, `[4]` = a value derived from the
  buffer address, a size and the format). No store into the image was seen.
- **FFNT/CFNT (`00420F0C`)** walks the file's sections by their size fields (`piVar3 + piVar3[1]`), looking for a tag,
  and returns the section's address; no store into the image was seen.
- **FLYT (`00404664`, 1,556 bytes)** only the first screen of its decompile was read, and a search for stores into the
  buffer gave none; not checked in depth.
- The audio containers (`CSAR`, `CWAV`, `CBNK`) were not read.

So of the formats read: SARC keeps offsets, BCH writes 32-bit addresses into the image in place, FLIM and FFNT read
by offset; BYML, layouts and audio: not checked.

## 5. Fixed 3DS addresses used as pointers

Searching all sources for the 3DS's fixed regions (`0x1FF8xxxx`, `0x1F00xxxx`, `0x1F30xxxx`, `0x1EC0xxxx`) as numbers:
**four source files and one function family**, not the widespread pattern the story guessed.

- `0010A98C.c:9`: `u8 *base = (u8 *)0x1FF80000u;` (the shared memory page the kernel fills in: system time and
  similar; a pointer).
- `0010A644_replace_pragma1126.c:208` and `0010A574_replace_pragma1126.c:208`: `(uint)0x1F300000u <= *puVar4`, an
  address range test against the VRAM's second bank (a compare, with the pointer taken from the data).
- `func_00600660.cpp`: a mode map returning `0x1F000000u`, `0x1F180000`, `0x1F300000`, `0x1F380000` (VRAM bank
  addresses, handed to the GPU and not dereferenced in this source).
- `__svc` (the kernel call instruction) appears in 47 sources; the IPC buffers are reached through the thread-local block,
  which the launcher rewrites to `albw_tls()` (section 1). No other fixed MMIO or IPC addresses were found by this search.

Not checked: addresses built at run time (a base plus an offset), which the search cannot see, and any 0x14000000
heap-base arithmetic.

## 6. What the other two ports did

From their own pages (read from the repositories' web pages; the quotes are close, not byte-verified):

- **albw-native** (GPL-2, European release): "The game code keeps the 3DS's 32-bit memory layout, so on ARM it is built
  as a 32-bit ARM program (ARMv8 in AArch32)" (README). It runs on 64-bit ARM Linux systems whose CPU and kernel run
  32-bit programs, and the Android app is 32-bit. `native/64BIT.md` describes an x86-64 "low-4GB mode": game pointers are
  `T *ALBW_GP`, clang's `__ptr32 __uptr`, "function-local pointers keep 8 bytes", game-data pointer words stay 4 bytes
  (`R_X86_64_32`), VRAM, heap and device memory and the main stack come from `MAP_32BIT` allocations, the TLS block
  `albw_tls()` uses one low page per thread, and `albw_check_low()` is fatal if an address handed to the game is 2 GiB
  or more. Issue #64 (a third party asks for an arm64 / iOS build): the author says the low-4GB mode cannot work on arm64
  macOS because the whole low 4 GiB is `__PAGEZERO`, and proposes a "guest-base model"; whether it was resolved: not found.
  The README also says the USA and Japanese releases do not work: the decompiled code is tied to the European release's
  addresses.
- **A Link Between Screens** (GPL-2, a static recompilation): its README says the ARM code is translated to C++ by
  `tools/albw/recomp/` and lists Windows x64, Linux AppImage, macOS (Apple Silicon) and Android. Its handling of the
  32-bit address space or of pointers in structs: not found in the README (no docs folder at its root).

Neither port was cloned and read; both statements are from their top-level pages and the one issue. A reading of
`native/64BIT.md` and `native/sdk/` is the next evidence worth getting if the low-4GB approach is considered.
