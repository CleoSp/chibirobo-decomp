# Chibi-Robo!

A work in progress decompilation of Chibi-Robo! for the GameCube.

[![Linked](https://cleosp.com/chibirobo-decomp/badges/linked.svg)](https://cleosp.com/chibirobo-decomp/)
[![Data](https://cleosp.com/chibirobo-decomp/badges/data.svg)](https://cleosp.com/chibirobo-decomp/)

[![Decompilation progress](https://cleosp.com/chibirobo-decomp/progress.svg)](https://cleosp.com/chibirobo-decomp/)

[Explore the interactive progress map](https://cleosp.com/chibirobo-decomp/).

Supported versions:

- `GGTE01`: USA rev 0
- `GGTJ01_01`: Japan rev 1
- `GGTP01`: Europe rev 0

This repository contains no game assets. You need your own copy of the game to build it.

## Dependencies

### Windows

Install [Python](https://www.python.org/downloads/) and add it to PATH, then install ninja with `py -m pip install ninja`. Use `py` instead of `python3` below.

### macOS

```sh
brew install python ninja
```

### Linux

Install Python 3.10 or later and ninja with your package manager.

The build downloads its compiler and other tools on first run.

## Building

Clone the repository:

```sh
git clone https://github.com/CleoSp/chibirobo-decomp.git
cd chibirobo-decomp
```

Put an ISO, RVZ or CISO of your game in the folder for its version: `orig/GGTE01/`, `orig/GGTJ01_01/` or `orig/GGTP01/`.

Configure and build:

```sh
python3 configure.py
ninja
```

To pick a version, add `--version GGTE01`, `--version GGTJ01_01` or `--version GGTP01` to the configure command.

The build checks the DOL and 16 RELs against the originals. Unfinished units still link original code.

## Progress site

The Progress workflow rebuilds all three versions on the self-hosted runner,
then publishes the interactive page and README badges to
[cleosp.com/chibirobo-decomp](https://cleosp.com/chibirobo-decomp/). It runs when
source, config, or tools change on the default branch, and can also be run from
the Actions tab. Failed builds leave the last published page in place.

The normal progress and baseline reports use the pinned objdiff defaults and
exclude local symbol mappings. Standalone assembly contributes to the retail
totals and is excluded from C and C++ progress. Linked progress uses code
bytes from units built from source. The workflow verifies each build against
retail hashes before publishing.

The first milestone is 99% fuzzy matching. The later milestone is 100% exact
source linkage with passing retail checksums for all three versions.

The runner needs `CHIBIROBO_ORIG` set to its local `orig/` folder. Only the
progress report goes to GitHub; the discs stay on the runner. In the repo’s
Pages settings, the publishing source should be **GitHub Actions**.

## Diffing

Once the first build succeeds, open [objdiff](https://github.com/encounter/objdiff/releases), set its project directory to your clone and select a unit. objdiff reads the generated `objdiff.json` and rebuilds automatically when source, header or config files change.

Write reconstructed routines in C or C++. Assembly can be kept in comments as a
reference.

Ninja reads the checked-in split and symbol files without rewriting them. To regenerate them deliberately, run DTK directly for the version you are editing.

```sh
build/tools/dtk dol split config/GGTE01/config.yml build/GGTE01
```

Before opening a pull request, compile all source:

```sh
ninja all_source progress
```

Include your source and config changes in the pull request. Keep game files and build output out of it.

## Modding

Configure with `--non-matching` to build modified or non-matching code:

```sh
python3 configure.py --non-matching
ninja
```

The output DOL is written to `build/GGTE01/main.dol`, or to the folder for the version you built.

## English Wii disc

The Wii release (`R24J01`, *Wii de Asobu Chibi-Robo!*) only came out in Japan. Brand Newman's fan translation, the "Chibi-Robo English translation patch for the Wii" v1.01, turns it into English. It is a Riivolution patch, a replacement `main.dol` and disc files; get it from its [GBAtemp thread](https://gbatemp.net/threads/chibi-robo-english-translation-forwii.602928/). This repository contains nothing of it.

You need your Japanese disc as an ISO, WBFS, CISO, WIA, WDF or RVZ image, the patch unpacked (`PATCH` below is the folder holding `SD Card`) and [Wiimms ISO Tools](https://wit.wiimm.de) (`wit` on your `PATH`, or the one `--wit` names). An RVZ image is read with dtk: the one on your `PATH`, else `build/tools/dtk` (`dtk.exe` on Windows; the first build downloads it), or the one `--dtk` names.

Without building, write the patch into a new image (your image is not changed; the output name's ending picks `.iso`, `.wbfs`, `.ciso` or `.wia`):

```sh
python3 tools/riivolution_disc.py R24J01.iso "PATCH/SD Card/riivolution/Chibi_eng.xml" "PATCH/SD Card" Chibi-Robo-en.iso
```

Built from source: put your Japanese disc image (ISO, RVZ or CISO, as under Building) in `orig/R24J01/`. The game's text is not in this repository, the build reads it from a `main.dol`, and `--text-dol` takes the patch's. Its path may not contain spaces or shell characters. Then put the built `main.dol` into a copy of the patch and write the image from that:

```sh
cp "PATCH/SD Card/CHIBI_eng/main.dol" orig/R24J01/text.dol
python3 configure.py --version R24J01 --non-matching --text-dol orig/R24J01/text.dol
ninja
cp -r "PATCH/SD Card" build/patch
cp build/R24J01/main.dol build/patch/CHIBI_eng/main.dol
python3 tools/riivolution_disc.py R24J01.rvz build/patch/riivolution/Chibi_eng.xml build/patch Chibi-Robo-en.iso
```

This `main.dol` is not the patch's: the `Equivalent` units are compiled from source, which lays the file out differently, and `game/wii/ut.cpp` still comes from the disc's code, so the patch's change to its full-width digit table is missing and those digits stay full-width. The game draws them with the console's system font, so numbers may show wrongly on a non-Japanese console. Configure without `--text-dol` to go back to the disc's text.

[Credits and license notices](NOTICE)
