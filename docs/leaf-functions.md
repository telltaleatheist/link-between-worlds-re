# Leaf functions: the candidates for the first hand-ported batches

From `tools/leaf_candidates.py` (ALBW-70). An unmatched function is a candidate when its code makes no call (or calls only a function already ported), stores only to the stack, and loads only from the stack, the literal pool or read-only data (`0x693000` to `0x6FE5F8`). It is a filter on the code, not a proof: a function that is only handed a pointer, or whose behavior leans on state through a register the filter followed wrongly, is found out by its differential test and goes back here marked. Counts and addresses only.

No hold any more: these candidates were the limit of what could be ported before the 64-bit plan (#834). The owner chose native objects on 2026-12-16 (#847), which lifts that hold: any function may be ported, under the rules of `docs/native-objects.md`. This list stays a source of small, self-contained functions.

267 candidates left (those ported are listed at the end), 41.89 KB of 6981 unmatched functions looked at (pure leaf: 4 functions, 1.52 KB; scalar-pointer: 263 functions, 40.38 KB).

| Subsystem | Functions | KB |
|---|---:|---:|
| unknown | 167 | 24.21 |
| enemies | 42 | 6.00 |
| sdk/system | 18 | 4.23 |
| sound-lib | 7 | 1.71 |
| player | 12 | 1.67 |
| graphics-code | 5 | 1.58 |
| engine | 9 | 1.28 |
| crt/runtime | 2 | 0.76 |
| game-ui | 5 | 0.46 |

Rejected for: call 3156, load through an unknown pointer 2244, block transfer through a pointer 572, store off the stack 314, arguments outside the C registers 179, branch out 72, svc 32, atomic memory access 12, undecodable word 11, no return 7, bx register 3, write to pc 3, coprocessor 1.

| Address | Bytes | Subsystem | Category | Calls |
|---|---:|---|---|---|
| `001097A4` | 88 | engine | scalar-pointer |  |
| `0010B7D8` | 88 | engine | scalar-pointer |  |
| `0010BF5C` | 120 | sdk/system | scalar-pointer |  |
| `0010C51C` | 112 | unknown | scalar-pointer |  |
| `0010C5EC` | 144 | graphics-code | scalar-pointer |  |
| `0010C67C` | 356 | graphics-code | scalar-pointer |  |
| `0010E66C` | 224 | crt/runtime | scalar-pointer |  |
| `0010EA08` | 224 | unknown | scalar-pointer |  |
| `0010F924` | 52 | unknown | scalar-pointer |  |
| `001104E4` | 556 | crt/runtime | pure leaf | 00110384 |
| `00114E74` | 228 | engine | scalar-pointer |  |
| `0011E4B4` | 168 | engine | scalar-pointer |  |
| `0011FE98` | 208 | engine | scalar-pointer |  |
| `0013DC0C` | 92 | enemies | scalar-pointer |  |
| `00149B68` | 108 | player | scalar-pointer |  |
| `00149C2C` | 120 | player | scalar-pointer |  |
| `00149CA4` | 136 | player | scalar-pointer |  |
| `00165D88` | 152 | unknown | scalar-pointer |  |
| `0016F8C4` | 144 | enemies | scalar-pointer |  |
| `00172498` | 180 | unknown | scalar-pointer |  |
| `0017D3D8` | 148 | enemies | scalar-pointer | 00115C54 00115C54 |
| `00183A34` | 180 | player | scalar-pointer | 00115C70 |
| `001913DC` | 184 | enemies | scalar-pointer |  |
| `001ACE40` | 100 | enemies | scalar-pointer |  |
| `001ACEA4` | 100 | enemies | scalar-pointer |  |
| `001D1598` | 92 | enemies | scalar-pointer |  |
| `001DA26C` | 220 | unknown | scalar-pointer | 00491E80 001157FC 001157FC |
| `001DB854` | 40 | player | scalar-pointer |  |
| `001E5CEC` | 76 | enemies | scalar-pointer |  |
| `001E5D38` | 112 | enemies | scalar-pointer |  |
| `001E6898` | 84 | enemies | scalar-pointer |  |
| `00220AE0` | 152 | unknown | scalar-pointer |  |
| `0022B080` | 64 | unknown | scalar-pointer |  |
| `0022B4B8` | 64 | unknown | scalar-pointer |  |
| `00233828` | 84 | enemies | scalar-pointer |  |
| `00234AA4` | 132 | enemies | scalar-pointer |  |
| `00234BEC` | 68 | enemies | scalar-pointer |  |
| `00239470` | 348 | enemies | scalar-pointer |  |
| `0023C204` | 92 | unknown | scalar-pointer | 004D82C4 00115D70 |
| `00244E68` | 404 | player | scalar-pointer | 00245484 00245484 00245484 00245484 00245484 00245484 00245484 00245484 00245484 00245484 |
| `0024959C` | 128 | enemies | scalar-pointer |  |
| `00255D48` | 292 | unknown | scalar-pointer |  |
| `00260700` | 172 | unknown | scalar-pointer |  |
| `00261574` | 64 | enemies | scalar-pointer |  |
| `0026EB74` | 132 | unknown | scalar-pointer | 00110D44 |
| `0026F0F0` | 52 | unknown | scalar-pointer |  |
| `0029FA1C` | 136 | unknown | scalar-pointer |  |
| `002A22CC` | 228 | enemies | scalar-pointer |  |
| `002A27C4` | 300 | enemies | scalar-pointer |  |
| `002A8E48` | 104 | enemies | scalar-pointer |  |
| `002B06B8` | 148 | unknown | scalar-pointer |  |
| `002C3098` | 28 | unknown | scalar-pointer |  |
| `002CEA4C` | 384 | unknown | scalar-pointer | 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC 002CEFDC |
| `002D3C74` | 96 | player | scalar-pointer |  |
| `002D4088` | 116 | unknown | scalar-pointer |  |
| `002DF5E0` | 88 | unknown | scalar-pointer |  |
| `002DFF7C` | 68 | unknown | scalar-pointer | 00110490 |
| `002E1904` | 228 | unknown | scalar-pointer |  |
| `002EB28C` | 124 | unknown | scalar-pointer | 004F8864 004F898C |
| `002F4C24` | 84 | enemies | scalar-pointer | 00115C54 00115C54 |
| `002FF488` | 56 | unknown | scalar-pointer | 00110490 |
| `00323DFC` | 140 | enemies | scalar-pointer | 001104E4 |
| `003241A4` | 216 | enemies | scalar-pointer | 004906A8 00490628 |
| `003242F8` | 176 | enemies | scalar-pointer | 00115C70 |
| `00324610` | 76 | enemies | scalar-pointer |  |
| `00327978` | 212 | unknown | scalar-pointer |  |
| `0032F52C` | 76 | enemies | scalar-pointer |  |
| `0033B128` | 364 | unknown | scalar-pointer | 00115C54 |
| `00341328` | 180 | unknown | scalar-pointer |  |
| `003413E4` | 116 | unknown | scalar-pointer | 00115C54 |
| `0034CAA0` | 80 | unknown | scalar-pointer | 0034CA24 |
| `00351BF8` | 132 | unknown | scalar-pointer | 00394E3C 00394E58 |
| `00354280` | 304 | enemies | scalar-pointer | 00115C54 00115C70 00115C54 00115C54 |
| `00359590` | 68 | unknown | scalar-pointer |  |
| `0036AFA8` | 108 | game-ui | scalar-pointer |  |
| `0036EA04` | 84 | unknown | scalar-pointer |  |
| `0036EAB4` | 68 | unknown | scalar-pointer |  |
| `00377220` | 104 | unknown | scalar-pointer |  |
| `00377288` | 116 | unknown | scalar-pointer |  |
| `00387CE4` | 44 | unknown | scalar-pointer |  |
| `00397400` | 160 | player | scalar-pointer | 0014D994 |
| `003CB2EC` | 240 | sdk/system | scalar-pointer |  |
| `003CBA44` | 160 | sdk/system | scalar-pointer |  |
| `003CBE60` | 36 | sdk/system | scalar-pointer |  |
| `003CBE84` | 192 | sdk/system | scalar-pointer |  |
| `003CC288` | 680 | sdk/system | scalar-pointer |  |
| `003CD000` | 240 | sdk/system | scalar-pointer |  |
| `003CD3DC` | 128 | sdk/system | scalar-pointer | 003CD388 003CD388 003CD388 003CD388 |
| `003CD4B4` | 112 | sdk/system | scalar-pointer |  |
| `003D20D8` | 100 | sdk/system | scalar-pointer | 00110490 |
| `003D33C4` | 400 | sdk/system | scalar-pointer |  |
| `003D3690` | 188 | sdk/system | scalar-pointer |  |
| `003D49C4` | 636 | sdk/system | scalar-pointer |  |
| `003D4CD4` | 100 | sdk/system | scalar-pointer |  |
| `003D5684` | 52 | sdk/system | scalar-pointer | 003D4CD4 |
| `003DA36C` | 32 | unknown | scalar-pointer |  |
| `003DFF78` | 304 | sound-lib | scalar-pointer |  |
| `003E00A8` | 156 | sound-lib | scalar-pointer |  |
| `003E099C` | 340 | sound-lib | scalar-pointer |  |
| `003E0B28` | 264 | sound-lib | scalar-pointer | 0058FAEC |
| `003E2FBC` | 80 | unknown | scalar-pointer |  |
| `003E4A54` | 224 | sdk/system | scalar-pointer |  |
| `003E5B78` | 260 | sdk/system | scalar-pointer | 001104E4 001104E4 001104E4 |
| `003E5D60` | 460 | sdk/system | scalar-pointer |  |
| `003E6DD4` | 396 | graphics-code | scalar-pointer |  |
| `003EB564` | 472 | graphics-code | scalar-pointer |  |
| `003FA02C` | 132 | unknown | scalar-pointer |  |
| `004032F0` | 112 | unknown | scalar-pointer |  |
| `00403EA0` | 120 | unknown | scalar-pointer |  |
| `00403F40` | 60 | unknown | scalar-pointer |  |
| `00405910` | 136 | unknown | scalar-pointer |  |
| `0040659C` | 196 | unknown | scalar-pointer | 003E183C |
| `00406674` | 64 | unknown | scalar-pointer | 00406660 00406660 |
| `00407FA4` | 140 | unknown | scalar-pointer |  |
| `00408974` | 156 | unknown | scalar-pointer | 00103CBC |
| `00408B94` | 52 | unknown | scalar-pointer |  |
| `00409258` | 240 | unknown | scalar-pointer |  |
| `00409838` | 196 | unknown | scalar-pointer | 0059069C |
| `00409CD8` | 88 | unknown | scalar-pointer |  |
| `0040CA14` | 168 | sound-lib | scalar-pointer |  |
| `0040D050` | 160 | sound-lib | scalar-pointer |  |
| `0040D2DC` | 356 | sound-lib | scalar-pointer |  |
| `0040ECC8` | 180 | unknown | scalar-pointer |  |
| `004112FC` | 80 | unknown | scalar-pointer |  |
| `00412FD4` | 88 | unknown | scalar-pointer |  |
| `00413320` | 76 | unknown | scalar-pointer | 0056AB4C |
| `00415750` | 160 | unknown | scalar-pointer | 00110490 |
| `0041AB08` | 128 | unknown | scalar-pointer | 00414BD8 |
| `0041B564` | 44 | unknown | scalar-pointer |  |
| `0041B590` | 220 | unknown | scalar-pointer | 00419534 |
| `0041BD4C` | 44 | unknown | scalar-pointer |  |
| `0041D5DC` | 56 | unknown | scalar-pointer |  |
| `0041E840` | 216 | unknown | scalar-pointer |  |
| `0041F33C` | 132 | unknown | scalar-pointer |  |
| `0041F3C0` | 124 | unknown | scalar-pointer | 00110D44 |
| `0041F43C` | 272 | unknown | scalar-pointer | 0041F3C0 0041F3C0 0041F3C0 00110D44 |
| `0041F54C` | 92 | unknown | scalar-pointer |  |
| `0041F734` | 152 | unknown | scalar-pointer | 0041F3C0 |
| `0041F7EC` | 80 | unknown | scalar-pointer |  |
| `0041FFDC` | 76 | unknown | scalar-pointer | 00110D44 |
| `00420074` | 156 | unknown | scalar-pointer | 00110D44 |
| `00420110` | 124 | unknown | scalar-pointer | 003E6A90 003E6A90 |
| `00421398` | 184 | unknown | scalar-pointer |  |
| `00421D24` | 100 | game-ui | scalar-pointer |  |
| `0042A064` | 192 | unknown | scalar-pointer |  |
| `0042D784` | 368 | unknown | scalar-pointer | 00115C70 00115DC8 00115C54 |
| `0043227C` | 248 | graphics-code | scalar-pointer | 00110490 |
| `004323A0` | 172 | unknown | scalar-pointer |  |
| `0043244C` | 88 | unknown | scalar-pointer |  |
| `00432EC0` | 136 | unknown | scalar-pointer |  |
| `00432F74` | 164 | unknown | scalar-pointer |  |
| `00433020` | 384 | unknown | scalar-pointer |  |
| `004331A0` | 44 | unknown | scalar-pointer |  |
| `004336CC` | 176 | unknown | scalar-pointer |  |
| `00434418` | 320 | unknown | scalar-pointer | 0011549C 001151CC 0011529C 001153A0 |
| `00435B54` | 148 | unknown | scalar-pointer |  |
| `00435ED0` | 572 | unknown | scalar-pointer | 001151CC |
| `0043627C` | 264 | unknown | scalar-pointer | 0011549C 001151CC 0011529C 001153A0 |
| `00437874` | 132 | unknown | pure leaf | 00115C70 0068A3EC 00115C54 |
| `00460FE8` | 36 | game-ui | scalar-pointer |  |
| `00462AA0` | 96 | game-ui | scalar-pointer |  |
| `00483614` | 132 | game-ui | scalar-pointer |  |
| `0048A374` | 368 | unknown | scalar-pointer |  |
| `0048B130` | 212 | unknown | scalar-pointer | 001119F4 00115DC8 |
| `0048B204` | 164 | unknown | scalar-pointer | 001119F4 00115DC8 |
| `0048B2A8` | 136 | unknown | scalar-pointer | 001119F4 00115DC8 |
| `0048B740` | 164 | unknown | scalar-pointer | 00115154 00115154 00115154 |
| `0048D934` | 44 | unknown | scalar-pointer |  |
| `00492780` | 72 | unknown | scalar-pointer |  |
| `004942DC` | 52 | engine | scalar-pointer |  |
| `00496358` | 80 | engine | scalar-pointer |  |
| `00499094` | 52 | unknown | scalar-pointer |  |
| `0049EF80` | 272 | engine | scalar-pointer | 00115C70 00115C70 |
| `004A72B4` | 64 | unknown | scalar-pointer |  |
| `004BDB64` | 72 | player | scalar-pointer | 00115C70 |
| `004C170C` | 48 | unknown | scalar-pointer |  |
| `004C6A78` | 180 | player | scalar-pointer | 0048AC68 |
| `004C7B7C` | 120 | player | scalar-pointer |  |
| `004CDA10` | 52 | unknown | scalar-pointer |  |
| `004D74E0` | 88 | unknown | scalar-pointer |  |
| `004D7FBC` | 152 | enemies | scalar-pointer | 00115154 00115154 |
| `004D8240` | 132 | enemies | scalar-pointer | 00115154 00115154 |
| `004D82C4` | 200 | enemies | scalar-pointer | 00115DC8 |
| `004D8548` | 264 | enemies | scalar-pointer |  |
| `004E1DDC` | 216 | unknown | scalar-pointer |  |
| `004ED394` | 116 | unknown | scalar-pointer |  |
| `004F1FB4` | 208 | unknown | scalar-pointer |  |
| `004F5390` | 260 | enemies | scalar-pointer |  |
| `004F5494` | 140 | enemies | scalar-pointer |  |
| `004F7D3C` | 192 | unknown | scalar-pointer |  |
| `004F8738` | 60 | unknown | scalar-pointer |  |
| `004F9554` | 64 | unknown | scalar-pointer |  |
| `004FCE34` | 168 | enemies | scalar-pointer |  |
| `00500034` | 60 | enemies | scalar-pointer |  |
| `00504AEC` | 216 | unknown | scalar-pointer | 001119F4 |
| `0051CD84` | 240 | enemies | pure leaf | 00111A64 |
| `0051CF68` | 184 | unknown | scalar-pointer |  |
| `0051D530` | 88 | unknown | scalar-pointer |  |
| `0051E6D0` | 112 | unknown | scalar-pointer |  |
| `0051E740` | 268 | enemies | scalar-pointer |  |
| `0052138C` | 72 | unknown | scalar-pointer |  |
| `00523718` | 92 | unknown | scalar-pointer |  |
| `00523958` | 132 | unknown | scalar-pointer | 00691F30 |
| `00523A64` | 88 | unknown | scalar-pointer |  |
| `00523C08` | 112 | unknown | scalar-pointer |  |
| `00523CE8` | 160 | unknown | scalar-pointer |  |
| `00527E00` | 56 | enemies | scalar-pointer |  |
| `00527E38` | 64 | enemies | scalar-pointer |  |
| `0052A024` | 56 | enemies | scalar-pointer |  |
| `0052EEA4` | 96 | player | scalar-pointer |  |
| `0052F654` | 56 | enemies | scalar-pointer |  |
| `0053007C` | 176 | enemies | scalar-pointer |  |
| `00537AD4` | 68 | unknown | scalar-pointer |  |
| `0053B588` | 296 | unknown | scalar-pointer |  |
| `00542AE4` | 64 | unknown | scalar-pointer |  |
| `00547B6C` | 48 | unknown | scalar-pointer |  |
| `0054DE54` | 192 | enemies | scalar-pointer |  |
| `0054FBC4` | 192 | unknown | scalar-pointer |  |
| `0054FF8C` | 236 | unknown | scalar-pointer |  |
| `00561600` | 160 | unknown | scalar-pointer | 00110D44 00110D44 |
| `005626C0` | 624 | unknown | scalar-pointer |  |
| `00562930` | 72 | unknown | scalar-pointer | 00562978 |
| `00562978` | 272 | unknown | scalar-pointer |  |
| `00562A88` | 156 | unknown | scalar-pointer |  |
| `00562B24` | 568 | unknown | scalar-pointer | 003CD000 00562D5C 00562D5C 00110D44 00562D5C 00562D5C 00110D44 00110D44 |
| `00562D5C` | 160 | unknown | scalar-pointer | 00110D44 00110D44 |
| `00562F64` | 356 | unknown | scalar-pointer | 003CD000 00110D44 00110D44 00110D44 |
| `00563220` | 144 | unknown | scalar-pointer |  |
| `00564538` | 160 | unknown | scalar-pointer | 00116224 |
| `00564688` | 68 | unknown | scalar-pointer |  |
| `005646CC` | 264 | unknown | scalar-pointer |  |
| `005647D4` | 248 | unknown | scalar-pointer |  |
| `0056497C` | 252 | unknown | scalar-pointer | 003CBE20 003CBE20 |
| `00566F70` | 304 | unknown | scalar-pointer | 00590D4C 00590D4C 00590D4C 00590D4C |
| `00569264` | 156 | unknown | scalar-pointer | 0059090C 0059090C |
| `0056A51C` | 112 | unknown | scalar-pointer |  |
| `0056A644` | 116 | unknown | scalar-pointer |  |
| `0056BA88` | 104 | unknown | scalar-pointer |  |
| `0056D40C` | 124 | unknown | scalar-pointer |  |
| `0056ED08` | 180 | unknown | scalar-pointer |  |
| `0056EDBC` | 68 | unknown | scalar-pointer |  |
| `0056EF40` | 116 | unknown | scalar-pointer |  |
| `0056EFDC` | 180 | unknown | scalar-pointer |  |
| `0056F15C` | 104 | unknown | scalar-pointer |  |
| `0056F268` | 104 | unknown | scalar-pointer |  |
| `0056F33C` | 104 | unknown | scalar-pointer |  |
| `0058073C` | 64 | unknown | scalar-pointer |  |
| `00580F4C` | 68 | unknown | scalar-pointer |  |
| `0059069C` | 624 | unknown | pure leaf | 0058FBFC 005919B4 |
| `005A1414` | 52 | unknown | scalar-pointer |  |
| `005A5A38` | 52 | unknown | scalar-pointer |  |
| `005A8148` | 44 | unknown | scalar-pointer |  |
| `005A85D4` | 92 | unknown | scalar-pointer |  |
| `005AE9C0` | 92 | unknown | scalar-pointer |  |
| `005B93DC` | 52 | unknown | scalar-pointer |  |
| `005B95F4` | 52 | unknown | scalar-pointer |  |
| `005BD7E4` | 48 | unknown | scalar-pointer |  |
| `005C1AE4` | 100 | unknown | scalar-pointer |  |
| `005D0C28` | 52 | unknown | scalar-pointer |  |
| `005E2E4C` | 136 | unknown | scalar-pointer |  |
| `005E3428` | 116 | unknown | scalar-pointer |  |
| `005E475C` | 248 | unknown | scalar-pointer |  |
| `005EE7D4` | 180 | unknown | scalar-pointer |  |
| `005F1DF8` | 52 | unknown | scalar-pointer |  |
| `005FEE34` | 120 | unknown | scalar-pointer |  |
| `005FF6E4` | 124 | engine | scalar-pointer |  |
| `00689E6C` | 240 | unknown | scalar-pointer |  |

## Ported (ALBW-70)

78 functions, 9.42 KB (pure leaf: 21 functions, 2.44 KB; scalar-pointer: 57 functions, 6.98 KB).

| Address | Bytes | Category |
|---|---:|---|
| `00106348` | 16 | pure leaf |
| `0010F8B8` | 48 | scalar-pointer |
| `001119F4` | 32 | scalar-pointer |
| `00114E20` | 84 | pure leaf |
| `00115074` | 60 | scalar-pointer |
| `001150CC` | 60 | scalar-pointer |
| `00115108` | 76 | scalar-pointer |
| `00115154` | 64 | scalar-pointer |
| `001151D8` | 20 | scalar-pointer |
| `001151F8` | 32 | scalar-pointer |
| `00115234` | 16 | scalar-pointer |
| `00115244` | 36 | scalar-pointer |
| `00115268` | 52 | scalar-pointer |
| `0011529C` | 260 | scalar-pointer |
| `001153A0` | 252 | scalar-pointer |
| `0011549C` | 168 | scalar-pointer |
| `00115570` | 28 | scalar-pointer |
| `0011558C` | 328 | scalar-pointer |
| `001156D4` | 296 | scalar-pointer |
| `001157FC` | 228 | scalar-pointer |
| `001158E0` | 60 | scalar-pointer |
| `0011591C` | 32 | scalar-pointer |
| `0011593C` | 36 | scalar-pointer |
| `00115960` | 304 | scalar-pointer |
| `00115A90` | 56 | scalar-pointer |
| `00115B14` | 40 | scalar-pointer |
| `00115B3C` | 44 | scalar-pointer |
| `00115C14` | 64 | scalar-pointer |
| `00115C54` | 28 | scalar-pointer |
| `00115C70` | 28 | scalar-pointer |
| `00115C8C` | 28 | scalar-pointer |
| `00115CA8` | 60 | scalar-pointer |
| `00115CE4` | 52 | scalar-pointer |
| `00115D18` | 60 | scalar-pointer |
| `00115D54` | 28 | scalar-pointer |
| `00115D70` | 24 | scalar-pointer |
| `00115D88` | 36 | scalar-pointer |
| `00115DAC` | 28 | scalar-pointer |
| `00115DC8` | 72 | scalar-pointer |
| `00115E10` | 40 | scalar-pointer |
| `00115E38` | 156 | scalar-pointer |
| `00116224` | 40 | pure leaf |
| `00245484` | 136 | pure leaf |
| `00260C78` | 152 | pure leaf |
| `002CEFDC` | 136 | pure leaf |
| `00300180` | 152 | pure leaf |
| `003239BC` | 24 | pure leaf |
| `003CC140` | 164 | pure leaf |
| `003D32CC` | 248 | pure leaf |
| `003E183C` | 144 | scalar-pointer |
| `003E18CC` | 180 | scalar-pointer |
| `003E19E8` | 60 | pure leaf |
| `003E1A70` | 188 | scalar-pointer |
| `003E1B2C` | 248 | scalar-pointer |
| `003E1C24` | 420 | scalar-pointer |
| `003E1E9C` | 164 | scalar-pointer |
| `00413B34` | 112 | pure leaf |
| `00413F10` | 108 | pure leaf |
| `0041CA24` | 32 | scalar-pointer |
| `0041D66C` | 44 | scalar-pointer |
| `0048B620` | 96 | scalar-pointer |
| `00490628` | 128 | pure leaf |
| `004906A8` | 124 | pure leaf |
| `00491404` | 176 | scalar-pointer |
| `004914B4` | 368 | scalar-pointer |
| `004918CC` | 108 | scalar-pointer |
| `00491B3C` | 204 | scalar-pointer |
| `00491C08` | 368 | scalar-pointer |
| `00491F5C` | 284 | scalar-pointer |
| `00492078` | 244 | scalar-pointer |
| `00492604` | 380 | scalar-pointer |
| `0049EEDC` | 164 | scalar-pointer |
| `004AD7A0` | 124 | pure leaf |
| `004BDFFC` | 280 | pure leaf |
| `0059090C` | 148 | pure leaf |
| `00590D4C` | 160 | pure leaf |
| `00691F18` | 16 | pure leaf |
| `00691F30` | 88 | pure leaf |
