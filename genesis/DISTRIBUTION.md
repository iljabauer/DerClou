# Der Clou! – Genesis / Mega Drive Edition: local package review

**Do not publish the drafts.** Both ZIPs now include the original
[PublicLicenceContract.doc](../PublicLicenceContract.doc) required by section II
and the [text copy](../PublicLicenceContract.txt). See the [outstanding
checks](#outstanding-release-checks) before distribution.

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

From the repository root, with Python 3.9+, all intended inputs in the Git
index (including the DOC and `genesis/licenses/`), local Git objects and an
existing final `build/genesis/DerClou.bin`:

```sh
python3 -B tools/genesis/package.py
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
replacing the drafts it reopens both ZIPs, requires one nonempty copy of each
notice and checks the archived DOC against the SHA-256 above. It cannot prove
the ROM boots, displays the notices or matches the supplied source.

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

The pinned `build-genesis.sh` image contains SGDK 2.11 and GCC 16.2.0.
SGDK's `license.txt`, `COPYING.RUNTIME`, `src/boot/sega.s`, `src/error_a.s`
and `src/tools_a.s` matched the [v2.11 sources](https://github.com/Stephane-D/SGDK/tree/ef9292c03fe33a2f8af3a2589ab856a53dcef35c).
Check `build/genesis/project/out/symbol.txt` again for each release build.
The review build includes `ldiv`/`lmul`, `MDDBG__ErrorHandler`, `aplib_unpack`,
`lz4w_unpack`, Z80 `drv_*` data, `font_default`, `sgdk_logo`, and libgcc
helpers including `__mulsi3` and `__udivsi3`. Unused gameplay features can
still ship linked data. Retain the SGDK and MD Debugger MIT notices, Sozobon
restrictions, GCC GPLv3 and Runtime Library Exception texts. Verify eligible
compilation and the rights for contributed unpackers and embedded assets;
the credits in source comments alone do not grant rights.

The developer archive includes the desktop reference, not compiled SDL
libraries. Keep the MXR copyright messages unchanged. Follow `mame.txt`
§§VI–VII for `src/sound/fmopl.c` (noncommercial use and free full source);
check §III's ROM-hosting conditions before selecting a distribution site.
Confirm permissions for Markus Wolf's IFF ANIM decoder as adapted by Oliver
Gantert (`src/intro/iffanim.*`), the other desktop contributions, and all
game data including the CD recordings in `gamedata/AUDIO/`. Presence in a
public download or inclusion in the credits is not evidence of clearance.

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

1. Reconcile all changes and raw materials with the index. Extract the developer
   ZIP into an empty directory and rebuild there with `./build-genesis.sh`
   (preload its pinned SGDK image for offline work). Compare the new ROM's
   SHA-256 to `INSTALL.txt`. Account for any missing inputs or differences.
2. Complete the [release checks](PLAN.md#release-checks), including playthrough,
   memory and timing, password entry, PAL/NTSC, both emulators and physical hardware.
   Check these lines for legibility in installation and on screen after startup,
   including when skipping the intro (`tools/genesis/convert_dialogue.py`):

   > basierend auf der Originalversion von neo Software
   >
   > Details darüber finden Sie unter www.neo.at

3. Confirm the contract's scope and current rights holder: section I still
   says `Xxxxxx` and names Windows platforms. Resolve the component rights
   above, verify that the ROM with instructions qualifies as an installable
   master and account for all required source and raw materials, including
   any external runtime sources needed beyond the pinned build environment.
   Retain `Der Clou!` with additions only and credit neo Software Produktions
   GmbH. Use the neo mark only as permitted by section III.
4. Section II requires both versions to be publicly accessible free of charge;
   distribution must be noncommercial. It also requires delivery of a runnable
   master and **all** changed or newly created materials, including source and
   raw graphics, to the licensor within **14 calendar days of completion**.
   The contract specifies `office@neo.at` and a subject including `Open Source`
   and the product name. Verify the delivery route and record completion and
   delivery dates. The release owner remains responsible for these steps.
