# Der Clou! – Genesis / Mega Drive Edition: local package review

**Do not publish the drafts.** Both ZIPs must include the original
[PublicLicenceContract.doc](../PublicLicenceContract.doc) required by section II
and should retain the [text copy](../PublicLicenceContract.txt). Existing ZIPs
can belong to an earlier cartridge even when their manifest verifies. Compare
the embedded ROM and both installation digests with the intended six-button
image and check the developer sources against the frozen index. See the
[outstanding checks](#outstanding-release-checks) before distribution.

## Original contract provenance

The 39,424-byte Word file was copied unchanged from the [historical SDL
port](https://raw.githubusercontent.com/vcosta/derclou/10aac89772d9fe4e616435f9dbb6012cfd664357/publiclicencecontract.doc).
Its SHA-256 is `7d57fbba6b46cea4e371160c17aa4561013324f57f29e800338a9e90c6ec1028`.
It matches the root `PublicLicenceContract.doc` in both mirrored original
source archives byte for byte. Their accompanying `PublicLicenceContract.txt`
also matches this repository's initial import (`e2f2e31`) before recoding.

| SourceForge mirror | ZIP SHA-256 |
| --- | --- |
| [CLOU_SRC_BASE.zip](https://downloads.sourceforge.net/project/cloureboot/Original%20Game%20Files/Source%20Files/BASE/CLOU_SRC_BASE.zip) | `edb1a84ab561bf23c01a9f9ffaa794d50c842555278e49ebeeed49bde11cf37b` |
| [CLOU_SRC_INTRO.zip](https://downloads.sourceforge.net/project/cloureboot/Original%20Game%20Files/Source%20Files/INTRO/CLOU_SRC_INTRO.zip) | `482b179dba4d84d7b4788d9897ad8f134252a747ae05c79c25b9455ae3823a4b` |

## Prepare and verify offline

For an integrated check on Linux arm64 with the [emulator and SDL
prerequisites](HARDWARE.md#before-flashing) and the cached build image, run
`python3 -B genesis/tests/validate.py --local-release -j 6`. This rebuilds
the cartridge, checks the linked runtime, runs the software tests, replaces
both local ZIPs twice and executes the developer ZIP's build. Use trusted
inputs. Stage all intended package files first: the check rejects unstaged
changes and untracked, non-ignored files under the package paths. It checks
the index again before packaging and after the rebuild. The validation
directory's `SHA256SUMS` records the cartridge, symbols, cores, both ZIPs
and their manifest. Run `sha256sum -c <validation-directory>/SHA256SUMS`
from the repository root before using the drafts. Repackaging or editing
the indexed files requires fresh checks. No upload or delivery takes place.

Run the [launcher regression](../tools/genesis/macos/README.md#linux-gx-regression)
separately with the same ROM and symbols. The Linux test calls the player's
input, RGB and PCM code. A release still needs the [signed app and physical
keyboard checks](../tools/genesis/macos/README.md#native-apple-silicon-check).

### Package checks only

From the repository root, with Python 3.9+, all intended inputs in the Git
index (including the DOC and `genesis/licenses/`), local Git objects and an
existing final `build/genesis/DerClou.bin`:

```sh
python3 -B tools/genesis/package.py
python3 -B genesis/tests/distribution.py --archives-only
(cd build/genesis/packages && shasum -a 256 -c SHA256SUMS)
for zip in build/genesis/packages/DerClou-Genesis-*.zip; do
    unzip -p "$zip" PublicLicenceContract.doc | shasum -a 256
done
```

This uses Python's standard library and read-only Git commands. It does not
build, fetch, publish or contact the licensor. Only use results after a
successful run: older files may remain after an error. The packager checks
the cartridge size, identity and attribution, reset vector, inclusive ROM range,
4 MiB unbanked limit, absence of backup RAM and big-endian word checksum. Before
replacing the drafts it reopens both ZIPs and requires one nonempty copy of
each notice. `NOTICE_SHA256` pins the DOC, text copy, COSP credits, MAME terms
and five third-party license texts, including their line endings. Recheck
sources before changing a digest. The packager also requires the desktop
`fmopl.c`/`.h` and the copyright and permission block in all five MXR files.
`--archives-only` compares the archives, index, complete installation text,
manifest and local ROM without extracting or executing the ZIP. These checks
cannot prove the ROM boots, displays the notices or matches the supplied source.

The ignored `build/genesis/packages/` directory contains:

- `DerClou-Genesis-binary.zip` — the verified `DerClou.bin` and common files.
  Extract it and follow `INSTALL.txt` to load the image with a separately
  supplied emulator or compatible flash cartridge.
- `DerClou-Genesis-developer.zip` — common files plus the indexed cartridge
  source, tests and docs in `genesis/`, `build-genesis.sh`, Python tools in
  `tools/genesis/`, all `gamedata/` (including original pictures, intro, music,
  voice and samples), `README.md`, and the SDL reference `src/` and build
  scripts. The SDL code includes its original FM sound generator source.
  The Apple Silicon launcher is included as source only: `Play Genesis.command`,
  `tools/genesis/macos/player.m` and `tools/genesis/macos/Info.plist`. Neither
  ZIP supplies an app, emulator core, SDK image or build directory. Running the
  optional launcher can download Genesis Plus GX and build a local app containing
  that core. The app is outside this review and must not be redistributed.
- `SHA256SUMS` — SHA-256 digests of the two ZIPs.

Common files: `PublicLicenceContract.doc`, `PublicLicenceContract.txt`,
`cosp-0.8.txt`, `mame.txt`, the [runtime notices](licenses/README.md) in
`genesis/licenses/` and a generated UTF-8 `INSTALL.txt` with the product name,
both required notices, installation and build instructions and the ROM SHA-256.

**The developer package uses the Git index.** Staged changes count; unstaged
edits and untracked files do not. In particular a new converter or source file
will be missing until tracked. The ROM is the only file taken from `build/`.
With identical indexed inputs, packager and ROM, repeat runs should give
identical hashes: entries use fixed ordering, timestamps, indexed permissions
and no compression. Run twice and compare `SHA256SUMS` to check this.

## Runtime and source review

The pinned `build-genesis.sh` image (Linux arm64) uses SGDK 2.11 and
`m68k-elf-gcc` 16.2.0. Its `/opt/sgdk` license, runtime exception,
`src/boot/sega.s`, `src/error_a.s`, `src/task.s`, `src/tools_a.s`, six Z80
driver `.s80` files and the inputs in `res/libres.res` matched the
[v2.11 sources](https://github.com/Stephane-D/SGDK/tree/ef9292c03fe33a2f8af3a2589ab856a53dcef35c).
The [notice index](licenses/README.md) links to the original texts. The
Sozobon text is from `sega.s:165–173` with comment markers removed.

After each build, run `python3 -B genesis/tests/runtime.py` to check the
patched ROM and its matching `build/genesis/project/out/symbol.txt` against
the cached image with networking disabled. `--objects DIR` accepts the
extracted library members instead. The expected object hash is from Linux
arm64. Review toolchain differences before changing it. The comparison
applies `R_68K_32` and `R_68K_PC8` relocations, includes the initialized
task data and checks the Sozobon arithmetic separately by digest.

- `libmd.a`: `tools_a.o` contains separate sections for `aplib_unpack`
  (168 bytes), `lz4w_unpack` (5,056 bytes) and `qsort`. Both unpackers are
  present. The `qsort` section and the separate MiniMusic driver were absent.
  The ROM also contains the `error_a.o` debugger with its 760-byte font,
  all six `drv_*` payloads, `smp_null`, `smp_null_dpcm` and the `libres.o`
  resource data. Both `font_default` and `sgdk_logo` carry compression value
  1 (`COMPRESSION_APLIB` in `inc/tools.h`). `src/vdp.c` loads the default
  font during initialization. Disabling the logo leaves its bytes in ROM.
- `libgcc.a`: `__mulsi3`, `__divsi3`, `__udivsi3`, `__modsi3`, `__umodsi3`
  resolve to `libgcc/config/m68k/lb1sf68.S`. The GCC 16.2.0 file specifies
  GPLv3 or later with Runtime Library Exception 3.1. SGDK's release rules
  use GCC LTO and link `sega.o` (including Sozobon's `ldiv`/`lmul`),
  `libmd.a` and `-lgcc` with `-nostdlib`. Verify eligible compilation
  for all target code before relying on the exception.

SGDK imported the [aPLib routine](https://github.com/Stephane-D/SGDK/commit/0e408d37b87e65c74902d4224656b41255743ab7)
in 2014 and [LZ4W](https://github.com/Stephane-D/SGDK/commit/5cef923d6833450aa40b14a93be37ce6cab75590)
in 2016, before its [switch to MIT](https://github.com/Stephane-D/SGDK/commit/5f9a73905e262356e4c1b16846f541c8fb7ff0b8).
Later LZ4W changes credit [HpMan](https://github.com/Stephane-D/SGDK/commit/1a73692136756000613eb459eabba834cea3f00f)
and [Malachi](https://github.com/Stephane-D/SGDK/commit/847c9cc34cb04db9eabc08dc5ddf7f711663cf3b).
`tools_a.s` gives credits but no separate terms for these contributions.
Confirm coverage under SGDK's license or obtain applicable terms for the
assembly contributions and artwork. The Java packer documentation alone
cannot establish rights for the linked code.

The developer archive includes the desktop reference, not compiled SDL
libraries. Keep the MXR copyright messages unchanged. Follow `mame.txt`
§§VI–VII for `src/sound/fmopl.c` (noncommercial use and free full source);
check §III's ROM-hosting conditions before selecting a distribution site.
Confirm permissions for Markus Wolf's IFF ANIM decoder as adapted by Oliver
Gantert (`src/intro/iffanim.*`), the other desktop contributions, and all
game data including the CD recordings in `gamedata/AUDIO/`. Presence in a
public download or inclusion in the credits is not evidence of clearance.
The headers of `src/sound/fx.*` and `newsound.*` refer to accompanying
terms. Identify the applicable grant for those contributions. Review the
donation link in the packaged README and the proposed host for consistency
with free, noncommercial distribution. If `mame.txt` §III applies to the
site, warn visitors about ROM copyright and tell them to download only
ROMs they are legally entitled to obtain.

## Rebuild check

After creating both local packages, run `python3 -B genesis/tests/distribution.py`
from the repository root. This executes the developer ZIP's build script in a
fresh temporary directory under `build/genesis/packages/`. Use only the archives
you just built locally. The check verifies `SHA256SUMS`, both installation
notices, the file lists and the contents and modes of every indexed developer
input, then compares the archived, local and cleanly rebuilt cartridge.
Repackage after any index changes. On GX, `cartridge.py` checks the notice
glyphs against `MENU.FNT` after skipping the intro and on the end card;
`profile_rom.py` checks them after letting the intro play. Verify readability
and overscan separately on a television.

## Outstanding release checks

Recheck the runtime components listed above against the current cartridge.
The ROM uses German text for speech. The developer ZIP still includes
the original WAVs for the SDL reference; include them in the rights review.
Repeat the local [rebuild check](#rebuild-check), indexed file comparison
and `INSTALL.txt` digest verification for every new image or archive.
See [the work log](SCRATCHPAD.md) for the
two emulators, memory profile and password tests.

1. Complete [physical verification](HARDWARE.md) on both regions and
   check these lines for legibility in installation and on screen after startup,
   including when skipping the intro (`tools/genesis/convert_dialogue.py`):

   > basierend auf der Originalversion von neo Software
   >
   > Details darüber finden Sie unter www.neo.at

   On the 320×224 title the last glyph row is at y=218. Check both edges
   and the bottom of the picture after the full intro and after a skip.
   Record whether all words remain visible with normal TV overscan.
2. Confirm the contract's scope and current rights holder: section I still
   says `Xxxxxx` and names Windows platforms. Resolve the component rights
   above, verify that the ROM with instructions qualifies as an installable
   master and account for all required source and raw materials, including
   any external runtime sources needed beyond the pinned build environment.
   Retain `Der Clou!` with additions only and credit neo Software Produktions
   GmbH. Use the neo mark only as permitted by section III.
3. Section II requires both versions to be publicly accessible free of charge;
   distribution must be noncommercial. It also requires delivery of a runnable
   master and **all** changed or newly created materials, including source and
   raw graphics, to the licensor within **14 calendar days of completion**.
   The contract specifies `office@neo.at` and a subject including `Open Source`
   and the product name. Verify the delivery route and record completion and
   delivery dates. The release owner remains responsible for these steps.
4. Review the opening definition of licensee (modification or distribution),
   section IV's exclusion of licensor liability and obligation to indemnify
   the licensor for licensee-created versions, and section V's Austrian law
   and Vienna venue with a qualified reviewer. Establish the completion
   date for each version and check any existing deadlines promptly.

Keep a record for each version: owner, scope and permissions, completion
date, delivery deadline, tested ROM and archive hashes, public locations,
delivery contents, dispatch date and receipt. Account separately for the
section II developer distribution (all source and all image and sound
material used in development) and the licensor delivery (runnable master
and all changed or new product materials). Check the delivery inventory
against working files and raw originals outside the package selection.
A successful rebuild proves only that the supplied inputs and toolchain
