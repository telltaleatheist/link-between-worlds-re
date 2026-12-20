# US and European copies

The goal is "a US or a European dump". Everything read so far is from a US cartridge dump. We have no European dump, so what is said
about the European release here comes from `spacestate1/albw-native` (GPL-2, built on the European release; read at its master
`ef674086`, 2026-12-16) and from what our own US `code.bin` expects. Statements about the European release are marked "per albw-native":
none was checked against a European file. Addresses are the US binary's unless a line says EU.

## What our US binary expects

The game builds its folder names from strings in its own code, not from a format:

| What | Address (US `code.bin`) | Value |
|---|---|---|
| language setup, the function that picks the folder | `0x00297AD8` (called from `0x0014A6A4`) | reads the console's language with `0x003D239C`; sets a language byte and a folder name |
| region folder, default | `0x006A4554` | `"US"` (copied at object +8 with a length of 2) |
| language folder, default | `0x006A4548` | `"US_English"` (object +0x34), language byte 1 |
| language 1 (English) | `0x00297C20` | `"US_English"`, byte 1 |
| language 2 (French) | `0x00297C2C` | `"US_French"`, byte 3 |
| language 5 (Spanish) | `0x00297C38` | `"US_Spanish"`, byte 4 |
| any other language | falls through the compares at `0x00297B34`-`0x00297B48` | stays `"US_English"` |
| constructor of the same object | `0x00297C44`; strings at `0x00297E04` (`"JP"`) and `0x00297E18` (`"JP_Japanese"`) | the Japanese defaults, replaced by the function above |
| boot archives | `0x004ECD74` `"RegionBoot.szs"`, `0x004ECD8C` `"LanguageBoot.szs"`, loaded in `0x004ECA48` through `0x001E06D0` | |
| the path formats | `0x001E0AC0` `"Archive/%s"`, `0x001E0ACC` `"%s/%s"`, used in `0x001E06D0`'s cases | |

So in the US release the folders are literals: `/US/RegionBoot.szs` and `/US_English`, `/US_French`, `/US_Spanish`. A US copy has three
languages (the console's German and Italian fall to English, since only 1, 2 and 5 are tested). There is no `"EU"` or `"EU_..."`
string in the US binary (all strings searched for: `US`, `EU`, `JP`, `RegionBoot`, `LanguageBoot`, the language names and `%s_%s`). Which of
`0x001E06D0`'s cases builds which of `/<region>/RegionBoot.szs` and `/<language folder>/...` was not traced to the end: the dump shows
`RegionBoot.szs` in `/US/` and the code reads the region string at +8 and the language folder at +0x34 of one object.

## What a European copy holds, per albw-native

- **The release:** product code `CTR-P-BZLP` (the code checks the 9 characters `CTR-P-BZL` and refuses an `E` or `J` tenth:
  `native/sdk/fs.c:910-916`; our US dump is `CTR-P-BZLE`, and their issue list calls the US ROM `CTR-P-BZLE`: `ISSUES_TRIAGE.md:56`).
  The dump they ask for is No-Intro "0487 ... (Europe) (En,Fr,De,Es,It) Decrypted.3ds": 748,580,864 bytes, SHA-1
  `4d2da91fa0edef9eef07e471527461396cc3faf2`, and its `.code` SHA-1 is `2aeee593a695f2ce1196b844026567f227472f0b`
  (`README.md:17-28`, `STATUS.md:51-53`). The size of the European `code.bin` is not given anywhere I read (`tools/extract_code.py:17`
  checks only the hash). Our US `code.bin` is 6,455,296 bytes.
- **Title id:** `00040000000EC400` for the European game, by one inference: a run of the European game under an emulator wrote its texture
  dump under that folder (`native/DIDNT_WORK.md:77`), and their texture-pack loader looks for four ids, `EC300`, `EC400`, `EBF00` and `EC200`,
  of which it names `EC300` "the US game" (`native/render/texpack.c:111-112`). `EBF00` and `EC200` are not labeled; the Japanese id is not known here.
  Our US dump's is `00040000000EC300`.
- **Languages:** English, French, German, Italian and Spanish, "all in your ROM" (`README.md:230`); the console's codes 1-5
  (`native/sdk/services.c:512-520`: en 1, fr 2, de 3, it 4, es 5). Anything else falls to English (`services.c:522-525,570`).
- **Folders:** `EU_English` and so on: `README.md:287` writes the override path `EU_English/FieldLight.szs`, and `services.c:527` says the
  guest "must still ask for the EU English paths". So the region folder is `EU` by analogy with `US`; no one wrote `/EU/RegionBoot.szs`
  that I found, and the folder names `EU_French`, `EU_German`, `EU_Italian` and `EU_Spanish` are the same pattern, not read from a file.
  The boot loader in their route notes is the same function `RegionBoot.szs` / `LanguageBoot.szs` at `001E06D0` (`native/route/ROUTE.md:38`).

## Does the game's logic differ between releases?

What is known:

- The two binaries have the same functions at nearly the same places. albw-native's map from US to EU function addresses
  (`decomp/eu_usa_map.json`) has 25,986 entries, every one marked sure, and the EU address is the US one plus a small shift: 40 lower for
  11,149 functions, 36 lower for 4,975, 32 lower for 2,148, equal for 6,009, 4 higher for 348, 40 higher for 1,354, 20 higher for 2 and
  168 higher for 1. Of our 26,009 functions (`docs/port-inventory.tsv`), 38 (3,844 bytes) have no entry, and 15 entries do not start
  one of ours: the two programs cut a few functions at different places, or a few exist in only one.
- Their route notes work "USA addresses; EU in parentheses where it differs" (`native/route/ROUTE.md:25`) and their fixes are written
  against both: the same function bodies in both releases.
- Their status note says supporting the US release "would take weeks: a data-address map, the differing functions and every address in
  `native/`" (`STATUS.md:53-54`): the differing functions exist; the note does not list them or say what they do.

What is not known: whether any function whose address has shifted also behaves differently (a changed constant, a text or language
branch, a bug fixed in one release), because that needs both binaries side by side and we have one. The shifts are consistent with
small code changes (a few instructions, strings or literals) rather than rewrites, but that is a reading of the shifts, not a check.
Our port is built from the US binary, so for a US player it is the original; for a European player it is the same game up to the
differences above, and the only differences we know of are the text, the language folders and the product and title ids.

## What our readers do now

- **The language setup** (`0x00297AD8`) is ported (`src/game/app/engine_singleton.cpp`). The console's language and the
  other settings it reads come from `albw::SystemSettings`, which the platform answers from the settings file: by default
  what a US console gives (English), with a commented key for each (`docs/fixes.md`).
- **Language choice** (`src/platform/assets/message`) knows English, French, German, Italian and Spanish by their names, codes and
  locales (`de_DE.UTF-8`, `Deutsch`, `it-IT`, `italiano`...), and reads the language from any folder `<region>_<language>`.
- **`src/platform/assets/region`** finds the region from a RomFS's file list: the top-level folder holding `RegionBoot.szs` (so `US`
  or `EU`, or any other), its boot archive path, and the language folders with that prefix. Nothing assumes `US`. The fonts are in
  that boot archive (`docs/fonts.md`), the messages in the language folders (`docs/messages.md`).
- **`tools/dump_check.py`** reads the region from the product code as before, and now names the release (`A Link Between Worlds,
  Europe release`) from the product code or the title id, with a note when the two disagree or when a Link Between Worlds product code is
  not one it knows. It never refuses a copy for its region.
- The kit and the other readers do not look at a region. Not checked: the setup kit's own 3DS reader beyond that, which has no title id
  in it that I found.

## What cannot be checked without a European dump

- That `/EU/RegionBoot.szs` and `/EU_<language>` are the real folder names, and that the five languages are all of them.
- The title id `00040000000EC400` (an inference), and the European `code.bin`'s size and `.code` hash against a real file.
- Whether the language byte and folder logic in the European binary tests German (3) and Italian (4), and what bytes it stores.
- Whether the two programs behave identically function by function: a differential comparison of US and EU code needs the EU `code.bin`.
- Every other difference in data (text, fonts, any region-only archive).

A European dump from a friend's cartridge or the owner's own (made with the usual tools, the way the US one was) would let us check all of
this. Nothing here ever downloads one.
