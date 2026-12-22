# Der Clou! – Genesis / Mega Drive Edition: local package review

**Do not publish the drafts.** Section II of [PublicLicenceContract.txt](../PublicLicenceContract.txt)
requires the license in the original DOC form in both distributions. Only the
text is present. Both ZIPs carry it unchanged; renaming it would not supply the DOC.

## Prepare and verify offline

From the repository root, with Python 3.9+, local Git objects and an existing
final `build/genesis/DerClou.bin`:

```sh
python3 -B tools/genesis/package.py
(cd build/genesis/packages && shasum -a 256 -c SHA256SUMS)
```

This uses Python's standard library and read-only Git commands. It does not
build, fetch, publish or contact the licensor. Only use results after a
successful run: older files may remain after an error. The packager checks
the cartridge size, identity and attribution, reset vector, inclusive ROM range,
SRAM overlap if declared, and big-endian word checksum. It cannot prove the
ROM boots, displays the notices or matches the supplied source.

The ignored `build/genesis/packages/` directory contains:

- `DerClou-Genesis-binary.zip` — the verified `DerClou.bin` and common files.
  Extract it and follow `INSTALL.txt` to load the image with a separately
  supplied emulator or compatible flash cartridge.
- `DerClou-Genesis-developer.zip` — common files plus the indexed cartridge
  source, tests and docs in `genesis/`, `build-genesis.sh`, Python tools in
  `tools/genesis/`, all `gamedata/` (including original pictures, intro, music,
  voice and samples), `README.md`, and the SDL reference `src/` and build
  scripts. The SDL code includes its original FM sound generator source.
  No macOS launcher, console emulator core or build directory is bundled.
- `SHA256SUMS` — SHA-256 digests of the two ZIPs.

Common files: `PublicLicenceContract.txt`, `cosp-0.8.txt`, `mame.txt` and a
generated UTF-8 `INSTALL.txt` with the product name, both required notices,
installation and build instructions and the ROM SHA-256.

**The developer package uses the Git index.** Staged changes count; unstaged
edits and untracked files do not. In particular a new converter or source file
will be missing until tracked. The ROM is the only file taken from `build/`.
With identical indexed inputs, packager and ROM, repeat runs should give
identical hashes: entries use fixed ordering, timestamps, indexed permissions
and no compression. Run twice and compare `SHA256SUMS` to check this.

## Outstanding release checks

1. Reconcile all changes and raw materials with the index. Extract the developer
   ZIP into an empty directory and rebuild there with `./build-genesis.sh`
   (preload its pinned SGDK image for offline work). Compare the new ROM's
   SHA-256 to `INSTALL.txt`. Account for any missing inputs or differences.
2. Complete the [release checks](PLAN.md#release-checks), including playthrough,
   memory and timing, saves, PAL/NTSC, both emulators and physical hardware.
   Check these lines for legibility in installation and on screen after startup,
   including when skipping the intro (`tools/genesis/convert_dialogue.py`):

   > basierend auf der Originalversion von neo Software
   >
   > Details darüber finden Sie unter www.neo.at

3. Resolve the DOC requirement with the rights holder, review the scope of the
   supplied contract and third-party terms (including SGDK/runtime and the SDL
   sound code covered by `mame.txt`), and supply all applicable notices and
   materials before preparing release archives. Retain the original name with
   additions only, and the attribution to neo Software Produktions GmbH.
4. Section II requires both versions to be publicly accessible free of charge;
   distribution must be noncommercial. It also requires delivery of a runnable
   master and **all** changed or newly created materials, including source and
   raw graphics, to the licensor within **14 calendar days of completion**.
   The contract specifies `office@neo.at` and a subject including `Open Source`
   and the product name. These obligations remain with the release owner.
