#!/usr/bin/env python3

###
# Generates build files for the project.
# This file also includes the project configuration,
# such as compiler flags and the object matching status.
#
# Usage:
#   python3 configure.py
#   ninja
#
# Append --help to see available options.
###

import argparse
import sys
from pathlib import Path
from typing import Any, Dict, List

from tools.project import (
    Object,
    ProgressCategory,
    ProjectConfig,
    calculate_progress,
    generate_build,
    is_windows,
)

# Game versions
DEFAULT_VERSION = 0
VERSIONS = [
    "GGTE01",  # USA rev 0
    "GGTJ01_01",  # Japan rev 1
    "GGTP01",  # Europe
]

parser = argparse.ArgumentParser()
parser.add_argument(
    "mode",
    choices=["configure", "progress"],
    default="configure",
    help="script mode (default: configure)",
    nargs="?",
)
parser.add_argument(
    "-v",
    "--version",
    choices=VERSIONS,
    type=str.upper,
    default=VERSIONS[DEFAULT_VERSION],
    help="version to build",
)
parser.add_argument(
    "--build-dir",
    metavar="DIR",
    type=Path,
    default=Path("build"),
    help="base build directory (default: build)",
)
parser.add_argument(
    "--binutils",
    metavar="BINARY",
    type=Path,
    help="path to binutils (optional)",
)
parser.add_argument(
    "--compilers",
    metavar="DIR",
    type=Path,
    help="path to compilers (optional)",
)
parser.add_argument(
    "--map",
    action="store_true",
    help="generate map file(s)",
)
parser.add_argument(
    "--debug",
    action="store_true",
    help="build with debug info (non-matching)",
)
if not is_windows():
    parser.add_argument(
        "--wrapper",
        metavar="BINARY",
        type=Path,
        help="path to wibo or wine (optional)",
    )
parser.add_argument(
    "--dtk",
    metavar="BINARY | DIR",
    type=Path,
    help="path to decomp-toolkit binary or source (optional)",
)
parser.add_argument(
    "--objdiff",
    metavar="BINARY | DIR",
    type=Path,
    help="path to objdiff-cli binary or source (optional)",
)
parser.add_argument(
    "--sjiswrap",
    metavar="EXE",
    type=Path,
    help="path to sjiswrap.exe (optional)",
)
parser.add_argument(
    "--ninja",
    metavar="BINARY",
    type=Path,
    help="path to ninja binary (optional)",
)
parser.add_argument(
    "--verbose",
    action="store_true",
    help="print verbose output",
)
parser.add_argument(
    "--non-matching",
    dest="non_matching",
    action="store_true",
    help="builds equivalent (but non-matching) or modded objects",
)
parser.add_argument(
    "--warn",
    dest="warn",
    type=str,
    choices=["all", "off", "error"],
    help="how to handle warnings",
)
parser.add_argument(
    "--no-progress",
    dest="progress",
    action="store_false",
    help="disable progress calculation",
)
args = parser.parse_args()

config = ProjectConfig()
config.version = str(args.version)
version_num = VERSIONS.index(config.version)

# Apply arguments
config.build_dir = args.build_dir
config.dtk_path = args.dtk
config.objdiff_path = args.objdiff
config.binutils_path = args.binutils
config.compilers_path = args.compilers
# Required by fill_padding.py.
config.generate_map = True
# PAL pads with zeros; US and JP use ASCII '0'.
config.fill_padding = config.version != "GGTP01"
config.non_matching = args.non_matching
config.sjiswrap_path = args.sjiswrap
config.ninja_path = args.ninja
config.progress = args.progress
if not is_windows():
    config.wrapper = args.wrapper
# Don't build asm unless we're --non-matching
if not config.non_matching:
    config.asm_dir = None

# Tool versions
config.binutils_tag = "2.42-2"
config.compilers_tag = "20251118"
config.dtk_tag = "v1.8.4"
config.objdiff_tag = "v3.8.2"
config.sjiswrap_tag = "v1.2.2"
# wibo 1.2.0 cannot load sjiswrap.exe on macOS.
config.wibo_tag = "1.0.3"

# Project
config.config_path = Path("config") / config.version / "config.yml"
config.check_sha_path = Path("config") / config.version / "build.sha1"
config.asflags = [
    "-mgekko",
    "--strip-local-absolute",
    "-I include",
    f"-I build/{config.version}/include",
    f"--defsym BUILD_VERSION={version_num}",
]
config.ldflags = [
    "-fp hardware",
    "-nodefaults",
]
if args.debug:
    config.ldflags.append("-g")  # Or -gdwarf-2 for Wii linkers
if args.map:
    config.ldflags.append("-mapunused")
    # config.ldflags.append("-listclosure") # For Wii linkers

# Use for any additional files that should cause a re-configure when modified
config.reconfig_deps = []

# Optional numeric ID for decomp.me preset
# Can be overridden in libraries or objects
config.scratch_preset_id = None

# Base flags, common to most GC/Wii games.
# Generally leave untouched, with overrides added below.
cflags_base = [
    "-nodefaults",
    "-proc gekko",
    "-align powerpc",
    "-enum int",
    "-fp hardware",
    "-Cpp_exceptions off",
    "-O4,p",
    "-inline auto",
    '-pragma "cats off"',
    '-pragma "warn_notinlined off"',
    "-maxerrors 1",
    "-nosyspath",
    "-RTTI off",
    "-fp_contract on",
    "-str reuse",
    "-multibyte",  # For Wii compilers, replace with `-enc SJIS`
    "-i include",
    "-i include/stl",
    f"-i build/{config.version}/include",
    f"-DBUILD_VERSION={version_num}",
    f"-DVERSION_{config.version}",
    f"-DDTK_CONFIG_NONMATCHING={config.non_matching:d}",
]

# Debug flags
if args.debug:
    # Or -sym dwarf-2 for Wii compilers
    cflags_base.extend(["-sym on", "-DDEBUG=1"])
else:
    cflags_base.append("-DNDEBUG=1")

# Warning flags
if args.warn == "all":
    cflags_base.append("-W all")
elif args.warn == "off":
    cflags_base.append("-W off")
elif args.warn == "error":
    cflags_base.append("-W error")

cflags_game = [
    *cflags_base,
    "-RTTI on",
    "-use_lmw_stmw on",
    "-str reuse,readonly",
]

cflags_game_eh = [
    *cflags_game,
    "-Cpp_exceptions on",
]

# REL flags
cflags_rel = [
    *cflags_game,
    "-sdata 0",
    "-sdata2 0",
    "-pool off",
]

cflags_hsd = [
    *cflags_base,
]


def with_hsd_headers(flags: List[str]) -> List[str]:
    # Search HSD first to avoid Dolphin/dolphin collisions on case-insensitive disks.
    i = flags.index("-i include")
    return [*flags[:i], "-i include/hsd", *flags[i:]]


cflags_hsd = with_hsd_headers(cflags_hsd)
cflags_hsd_game = with_hsd_headers(cflags_game_eh)

cflags_sdk = [
    *cflags_base,
    "-fp_contract off",
    "-use_lmw_stmw on",
    "-str reuse,noreadonly",
    "-common off",
]

# Separate SDK headers avoid the same case-insensitive path collisions.
cflags_sdk_2004 = [
    *cflags_sdk[: cflags_sdk.index("-i include")],
    "-i include/sdk",
    "-i include/sdk/dolphin",
    "-i include/sdk/msl/c",
    "-i include/sdk/msl/c_math",
    "-i include/sdk/msl/c_ppc",
    "-i include/sdk/msl/cpp",
    "-ir include/sdk/private",
    *cflags_sdk[cflags_sdk.index("-i include") :],
    "-char unsigned",
    "-DSDK_REVISION=2",
    "-DVERSION=0",  # Upstream GameCube US define.
    "-D__GEKKO__",
]

# Metrowerks library flags
cflags_runtime = [
    *cflags_base,
    "-use_lmw_stmw on",
    "-str reuse,readonly",
    "-gccinc",
    "-common off",
    "-inline deferred",
]

cflags_trk = [
    *cflags_runtime,
    "-sdata 0",
    "-sdata2 0",
]

config.linker_version = "GC/2.6"


# Helper function for Dolphin libraries
def DolphinLib(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/1.2.5n",
        "cflags": cflags_sdk,
        "padding": "small_data",
        "progress_category": "sdk",
        "objects": objects,
    }


# Helper function for REL script objects
def Rel(lib_name: str, objects: List[Object]) -> Dict[str, Any]:
    return {
        "lib": lib_name,
        "mw_version": "GC/2.6",
        "cflags": cflags_rel,
        "progress_category": "rels",
        "objects": objects,
    }


US = "GGTE01"
JP = "GGTJ01_01"
PAL = "GGTP01"

Matching = True                   # Object matches and should be linked
NonMatching = False               # Object does not match and should not be linked
Equivalent = config.non_matching  # Object should be linked when configured with --non-matching


# Object is only matching for specific versions
def MatchingFor(*versions):
    return config.version in versions


def EquivalentFor(*versions):
    return config.non_matching and config.version in versions


config.warn_missing_config = False
config.warn_missing_source = False
config.libs = [
    {
        "lib": "game part 1",
        "mw_version": "GC/2.6",
        "cflags": cflags_game,
        "progress_category": "game",
        "objects": [
            Object(NonMatching, "game/sound.cpp"),
            Object(NonMatching, "game/frameevent.cpp"),
            Object(NonMatching, "game/globals.cpp"),
            Object(Matching, "game/gameinterval.cpp"),
            Object(Matching, "game/gamemoviecontrol.cpp", cflags=cflags_game),
            Object(NonMatching, "game/gamemovie.cpp", cflags=cflags_game),
            Object(NonMatching, "game/gamecbasevirt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cbasesetup.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cbaseboot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ccameraactionmaptarget.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/animsfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(MatchingFor(JP), "game/soundmenu.cpp"),
            Object(Matching, "game/micaudio.cpp"),
            Object(NonMatching, "game/gamemic.cpp"),
            Object(Matching, "game/micdetach.cpp"),
            Object(MatchingFor(PAL), "game/micdata.cpp"),
            Object(NonMatching, "game/stage.cpp"),
            Object(NonMatching, "game/xobjchrut.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xactdirection.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrutstatus.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamepadport.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjchrutvec.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamestatusmask.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrutmove.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrmenusel.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrhit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menupcstats.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcicon.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnwatts.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcinline.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdefaults.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjmaterial.cpp", cflags=with_hsd_headers(cflags_game)),
            *([Object(Matching, "game/xobjmatcolor.cpp", cflags=with_hsd_headers(cflags_game))]
              if config.version != JP else []),
            Object(NonMatching, "game/menumain.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cmenuinline.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlestep.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveexit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnquake.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cptcl.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/drsmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800985B4_text",
                    "GGTJ01_01": "auto_03_8009A034_text",
                    "GGTP01": "auto_03_8009A7F4_text",
                }[config.version],
                source="game/drsmenuopen.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80099224_text",
                    "GGTJ01_01": "auto_03_8009ACA4_text",
                    "GGTP01": "auto_03_8009B464_text",
                }[config.version],
                source="game/octamenudraw.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/drsmenulabel.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/drsmenuitems.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/drsmenuconfirm.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/octamenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/atcmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/atcmenuitems.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamexobjshadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjcoinflag.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E1440_text",
                    "GGTJ01_01": "auto_03_800E3184_text",
                    "GGTP01": "auto_03_800E3B10_text",
                }[config.version],
                source="game/xobjcoinupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjitemload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjitemflag.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordecareset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortaoreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennyreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormamareset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapareset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3gacha.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800BE930_text",
                    "GGTJ01_01": "auto_03_800C0600_text",
                    "GGTP01": "auto_03_800C0EE0_text",
                }[config.version],
                source="game/xactradarupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xactpopper.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800C0090_text",
                    "GGTJ01_01": "auto_03_800C1D60_text",
                    "GGTP01": "auto_03_800C267C_text",
                }[config.version],
                source="game/xactpopperupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800C186C_text",
                    "GGTJ01_01": "auto_03_800C353C_text",
                    "GGTP01": "auto_03_800C3E74_text",
                }[config.version],
                source="game/xactpopperflight.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjactorstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3reset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjpluginit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D9518_text",
                    "GGTJ01_01": "auto_03_800DB2B0_text",
                    "GGTP01": "auto_03_800DBBE8_text",
                }[config.version],
                source="game/xobjplugreset.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D6418_text",
                    "GGTJ01_01": "auto_03_800D81B0_text",
                    "GGTP01": "auto_03_800D8AE8_text",
                }[config.version],
                source="game/xobjradarcalibration.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xobjradarstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallse.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrmove.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D4368_text",
                    "GGTJ01_01": "auto_03_800D6100_text",
                    "GGTP01": "auto_03_800D6A38_text",
                }[config.version],
                source="game/xactliftinput.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xactliftitem.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3ride.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennyanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidercmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardrestore.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardcapture.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menumctestsub.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustageselect.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/atcmenuopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjanmqueue.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjtoon.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveerror.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evtinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavewrite.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjmapcolor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titleformat.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveformat.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardbanner.cpp", cflags=cflags_game),
            Object(NonMatching, "game/xactcarryoffset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjradaraim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrjointrot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordecacamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012F940_text",
                    "GGTJ01_01": "auto_03_80131520_text",
                    "GGTP01": "auto_03_8013214C_text",
                }[config.version],
                source="game/xobjactordeca.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjactortoyzobin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjradarturn.cpp", cflags=with_hsd_headers(cflags_game)),
            *([Object(Matching, "game/oxmenumarkdtor.cpp", cflags=with_hsd_headers(cflags_game))]
              if config.version != JP else []),
            *([Object(NonMatching, "game/oxmenumarkctor.cpp", cflags=with_hsd_headers(cflags_game))]
              if config.version != JP else []),
            Object(NonMatching, "game/game.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cgamector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamemain.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameosreport.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionevtctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactionevt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactions.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactionarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactionmap.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecgs.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xactliftobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cgameinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjreadinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactionreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecbase.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecmsg.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3ctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3dtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoydtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(MatchingFor(US, PAL), "game/ccameraactionareaexinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionletickerget.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infopointinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjflagsinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionletickerinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmyinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugcordpointpool.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennydtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormamadtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapadtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortaodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordecadtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjreadanmdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjreaddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjobjctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evtdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionareaexdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infopointdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/drsmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/atcmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xpaddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cptcldtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameobjupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamexobjdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cveccopy.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrvec.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugpoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmyctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrncolorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xactpoppershotctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjmapctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjlightctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcameractor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordecactor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactorfamilyctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoyctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjletickerctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjitemctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoinctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjsoundctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3pool.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfreector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjflagsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjattachmentctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordpointctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecmotioncontrolcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecamarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecounter.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameptcllink.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/progressive.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterfacecameraaction.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameccameraproj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameclightset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameccameraview.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionmapctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationnonector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/fbmirrorexpool.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameclight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecxobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecgenerator.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterfacecameraactiondtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cspritedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ctiledtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cfilearchivedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cfiletextdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cjarchivedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ctpldtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecfont.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecpadone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecfile.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ccolordtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cpaddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cmsgctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cmsgcursorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cgeneratorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/fbmirrorexdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactioneyedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameractor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cgschannelctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cshadowdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionscrolldtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionladrdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionanimdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionscroll2dtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionchasedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactiondefaultdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cprimitivedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecgschan.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecstopwatch.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecoordinfo.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cinterfacevectorinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjsdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/arcacheinfodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cjanimdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cpadexdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cursorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cxobjintpctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/titlector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/clightctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/fbmirrorex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cthread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnwipedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cobjarchivector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menuexctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnwipecircledtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/logodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnquakedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xsounddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcarddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/attrinfodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cgsscreendtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cfboutlinedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cstatus64dtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cfbtexeffvirt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cstatusdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cevtdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/csounddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cmoviedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecbaselight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gametitle.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamemenucursor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecobjarchive.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamemsgcursor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cmsgfontdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecinterpolation.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecinterpolationnone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameramementodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cobjvecdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cinterpolationlinearupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectornoneinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectorlinearinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseinoutinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseoutinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseoutdivideinterpolationdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/camareainfo.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cptcldust3dtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cptclonedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamexobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjflagsdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjcoindtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjsounddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfreedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjletickerdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ctrigondtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusitemsdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallstatus.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xactpoppershotdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjwireeffdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjcopterdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjattachmentdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjpopperdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjradardtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjoxdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcameradtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionletickerdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmalldtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmydtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamemenuex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamemsgglyph.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordnodedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjlightdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjmapdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/oxmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjhboxdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugcordpointdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlesave.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menuexload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlenocard.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/titleidlestates.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusdelay.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xactcarry.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menuscrollbar.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugcorddraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcmarkedpage.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidercarry.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchridle.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecvec.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cvec.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamereset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjpluganchor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cmenuupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrjoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionleticker.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrhide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800A30EC_text",
                    "GGTJ01_01": "auto_03_800A4B88_text",
                    "GGTP01": "auto_03_800A551C_text",
                }[config.version],
                source="game/xobjchreyemodel.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xobjchrjointpos.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugcord.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbsubwincam.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamefbsubwininit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcexit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menuexinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjpopper.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjletickerinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactrope.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800C5B98_text",
                    "GGTJ01_01": "auto_03_800C7930_text",
                    "GGTP01": "auto_03_800C81B4_text",
                }[config.version],
                source="game/xactropeupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/evtobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupclist.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcmarked.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnpause.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjsreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjfloor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactradarfade.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderdist.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoyut.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80121B08_text",
                    "GGTJ01_01": "auto_03_801236E8_text",
                    "GGTP01": "auto_03_80124314_text",
                }[config.version],
                source="game/xobjactortoyreset.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/menusavereread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoycmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactcopter.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800C2EB8_text",
                    "GGTJ01_01": "auto_03_800C4B88_text",
                    "GGTP01": "auto_03_800C54C0_text",
                }[config.version],
                source="game/xactcopterupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xactjumpweight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjchrupdateanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactormamaupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012684C_text",
                    "GGTJ01_01": "auto_03_8012842C_text",
                    "GGTP01": "auto_03_80129058_text",
                }[config.version],
                source="game/xobjactormamaframe.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/xobjchratc.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xactioninit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactive.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjwalk.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xacttumble.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspidersmallhide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menuflag.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3release.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdustevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardheader.cpp", cflags=cflags_game),
            Object(NonMatching, "game/memcardload.cpp", cflags=cflags_game),
            Object(NonMatching, "game/memcardscan.cpp", cflags=cflags_game),
            Object(NonMatching, "game/xobjactormamahide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_801285BC_text",
                    "GGTJ01_01": "auto_03_8012A19C_text",
                    "GGTP01": "auto_03_8012ADC8_text",
                }[config.version],
                source="game/xobjactormamaevent.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/titlereset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmysfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoytrex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8011B7EC_text",
                    "GGTJ01_01": "auto_03_8011D3CC_text",
                    "GGTP01": "auto_03_8011DFF8_text",
                }[config.version],
                source="game/xobjactortoyjoints.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjchratcanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoydraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012214C_text",
                    "GGTJ01_01": "auto_03_80123D2C_text",
                    "GGTP01": "auto_03_80124958_text",
                }[config.version],
                source="game/xobjactortoypartdraw.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xacttumblefade.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjflagsclear.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menustatusbgm.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menuiteminit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfloormask.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8008C274_text",
                    "GGTJ01_01": "auto_03_8008E06C_text",
                    "GGTP01": "auto_03_8008E2C8_text",
                }[config.version],
                source="game/xobjfloorcontact.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjcoinparam.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugrelease.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjradarinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmydraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardslot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusflags.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjcopter.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamemirrorpass.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlestates.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupclistpage.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjletickerdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactpoppershoot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjclamp.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactjump.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800CA0B4_text",
                    "GGTJ01_01": "auto_03_800CBE4C_text",
                    "GGTP01": "auto_03_800CC714_text",
                }[config.version],
                source="game/xactjumpupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjletickerclear.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3slide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012CA98_text",
                    "GGTJ01_01": "auto_03_8012E678_text",
                    "GGTP01": "auto_03_8012F2A4_text",
                }[config.version],
                source="game/xobjactortaocommand.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/xobjactortaostate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012D870_text",
                    "GGTJ01_01": "auto_03_8012F450_text",
                    "GGTP01": "auto_03_8013007C_text",
                }[config.version],
                source="game/xobjactortaoupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjactortaohide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmyshoot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3init.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamefbmirrorcam.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossgetup.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrradius.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmyshot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchridlejoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800AA070_text",
                    "GGTJ01_01": "auto_03_800ABB0C_text",
                    "GGTP01": "auto_03_800AC544_text",
                }[config.version],
                source="game/xobjchractionupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xacttumblering.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjshadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallshadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidershadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3nezumi.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupctext.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatuscode.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamedrawpass.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnscan.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugnodedraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnbox.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchredge.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfloorheight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcabort.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupccancel.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/efftrail.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavefile.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugcordreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrmenuopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveresult.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjobjrot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlechoice.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardpos.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titleinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveretry.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavewait.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoinfall.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveoverwrite.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdustpad.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugnode.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardack.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavereconnect.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardretry.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavenocard.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800B7D54_text",
                    "GGTJ01_01": "auto_03_800B9BFC_text",
                    "GGTP01": "auto_03_800BA2C4_text",
                }[config.version],
                source="game/xobjchrsuitmodel.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjchritem.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800B9134_text",
                    "GGTJ01_01": "auto_03_800BAFDC_text",
                    "GGTP01": "auto_03_800BB6A4_text",
                }[config.version],
                source="game/xobjchrsuit.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/menusavedone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardcheck.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrrestore.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapacmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012976C_text",
                    "GGTJ01_01": "auto_03_8012B34C_text",
                    "GGTP01": "auto_03_8012BF78_text",
                }[config.version],
                source="game/xobjactorpapaprop.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/xobjactorpapastate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80129EDC_text",
                    "GGTJ01_01": "auto_03_8012BABC_text",
                    "GGTP01": "auto_03_8012C6E8_text",
                }[config.version],
                source="game/xobjactorpapaupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjactorpapahide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8012BDE4_text",
                    "GGTJ01_01": "auto_03_8012D9C4_text",
                    "GGTP01": "auto_03_8012E5F0_text",
                }[config.version],
                source="game/xobjactorpapaevent.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjactortoyupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennyhide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80125514_text",
                    "GGTJ01_01": "auto_03_801270F4_text",
                    "GGTP01": "auto_03_80127D20_text",
                }[config.version],
                source="game/xobjactorjennyevent.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjchrreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnitems.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactradartarget.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardfinish.cpp", cflags=with_hsd_headers(cflags_game)),
            # The push step uses uninitialized horizontal tip offsets outside the four edge-angle ranges.
            Object(
                NonMatching,
                {
                    "GGTE01": "auto_03_800C494C_text",
                    "GGTJ01_01": "auto_03_800C661C_text",
                    "GGTP01": "auto_03_800C6F68_text",
                }[config.version],
                source="game/xactpushupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xactpushrelease.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdemoupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamedrawlist.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamelight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infopoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbsubwin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbmirror.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnwipe.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrncolordraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrncolor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/titlecardresult.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusavecheck.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/pointptcl.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplugnodes.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800DBDDC_text",
                    "GGTJ01_01": "auto_03_800DDB74_text",
                    "GGTP01": "auto_03_800DE4AC_text",
                }[config.version],
                source="game/xobjplugspark.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjarmyhit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrlook.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmywait.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderslot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjarmy.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E6FD0_text",
                    "GGTJ01_01": "auto_03_800E8D14_text",
                    "GGTP01": "auto_03_800E9578_text",
                }[config.version],
                source="game/xobjarmycommand.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E77F4_text",
                    "GGTJ01_01": "auto_03_800E9538_text",
                    "GGTP01": "auto_03_800E9D9C_text",
                }[config.version],
                source="game/xobjarmyactions.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E86F8_text",
                    "GGTJ01_01": "auto_03_800EA43C_text",
                    "GGTP01": "auto_03_800EACA0_text",
                }[config.version],
                source="game/xobjarmypatrol.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E9B7C_text",
                    "GGTJ01_01": "auto_03_800EB8C0_text",
                    "GGTP01": "auto_03_800EC124_text",
                }[config.version],
                source="game/xobjarmyupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjletickerride.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/oxmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoyattach.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cxobjrot.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3cmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrflash.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3spiderjank.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menumainlayout.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoysound.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E260C_text",
                    "GGTJ01_01": "auto_03_800E4350_text",
                    "GGTP01": "auto_03_800E4CDC_text",
                }[config.version],
                source="game/xobjletickerclearance.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjletickermove.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E322C_text",
                    "GGTJ01_01": "auto_03_800E4F70_text",
                    "GGTP01": "auto_03_800E58FC_text",
                }[config.version],
                source="game/xobjletickercommand.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E5688_text",
                    "GGTJ01_01": "auto_03_800E73CC_text",
                    "GGTP01": "auto_03_800E7CCC_text",
                }[config.version],
                source="game/xobjletickerupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800E4AAC_text",
                    "GGTJ01_01": "auto_03_800E67F0_text",
                    "GGTP01": "auto_03_800E70F0_text",
                }[config.version],
                source="game/xobjletickereffects.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xactpopperring.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjradar.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmalldraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdust.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800CBDCC_text",
                    "GGTJ01_01": "auto_03_800CDB64_text",
                    "GGTP01": "auto_03_800CE42C_text",
                }[config.version],
                source="game/xacthangupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xacthang.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800CE354_text",
                    "GGTJ01_01": "auto_03_800D00EC_text",
                    "GGTP01": "auto_03_800D09B4_text",
                }[config.version],
                source="game/xacttoolcontact.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjfree.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800DDB8C_text",
                    "GGTJ01_01": "auto_03_800DF8D0_text",
                    "GGTP01": "auto_03_800E025C_text",
                }[config.version],
                source="game/xobjfreeupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjdustbillboard.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3spider.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidercoin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormamacmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennycmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_801232AC_text",
                    "GGTJ01_01": "auto_03_80124E8C_text",
                    "GGTP01": "auto_03_80125AB8_text",
                }[config.version],
                source="game/xobjactorjennyframe.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xobjchranim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallclear.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/octamenuopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustatusitems.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menunewest.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardformat.cpp", cflags=cflags_game, extra_cflags=["-inline noauto"]),
            Object(NonMatching, "game/xobjchrfloor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfreeevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ccameraactionareaexm.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/atcvalues.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8009C398_text",
                    "GGTJ01_01": "auto_03_8009DE34_text",
                    "GGTP01": "auto_03_8009E754_text",
                }[config.version],
                source="game/atcavailability.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjreadwait.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjproject.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardread.cpp", cflags=cflags_game, extra_cflags=["-inline noauto"]),
            Object(NonMatching, "game/xobjactor3door.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoystate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmalldist.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/soundload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menustageselectopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menumctestsubinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3scale.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspider.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F31E0_text",
                    "GGTJ01_01": "auto_03_800F4F24_text",
                    "GGTP01": "auto_03_800F59A8_text",
                }[config.version],
                source="game/xobjspiderupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800EAF18_text",
                    "GGTJ01_01": "auto_03_800ECC5C_text",
                    "GGTP01": "auto_03_800ED4FC_text",
                }[config.version],
                source="game/xobjspidercarryanim.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F1B10_text",
                    "GGTJ01_01": "auto_03_800F3854_text",
                    "GGTP01": "auto_03_800F430C_text",
                }[config.version],
                source="game/xobjspiderhitupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800EF958_text",
                    "GGTJ01_01": "auto_03_800F169C_text",
                    "GGTP01": "auto_03_800F2154_text",
                }[config.version],
                source="game/xobjspiderdefeat.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F0090_text",
                    "GGTJ01_01": "auto_03_800F1DD4_text",
                    "GGTP01": "auto_03_800F288C_text",
                }[config.version],
                source="game/xobjspiderattack.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800EBE20_text",
                    "GGTJ01_01": "auto_03_800EDB64_text",
                    "GGTP01": "auto_03_800EE404_text",
                }[config.version],
                source="game/xobjspiderstates.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800EE050_text",
                    "GGTJ01_01": "auto_03_800EFD94_text",
                    "GGTP01": "auto_03_800F076C_text",
                }[config.version],
                source="game/xobjspiderencounter.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F2454_text",
                    "GGTJ01_01": "auto_03_800F4198_text",
                    "GGTP01": "auto_03_800F4C50_text",
                }[config.version],
                source="game/xobjspidermount.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F38F4_text",
                    "GGTJ01_01": "auto_03_800F5638_text",
                    "GGTP01": "auto_03_800F6140_text",
                }[config.version],
                source="game/xobjspidersetup.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(MatchingFor(PAL), "game/xobjspideranim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbosshit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderhit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardscanjob.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionletickerreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjmap.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3mtjank.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderdamage.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderbossse.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/octamenubob.cpp", source="game/xactattachmentfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3ptcl.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordecahead.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrshadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrn.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnroboeyes.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjox.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/octamenureset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menupcinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3draw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordend.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/atcvaluesinit.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline noauto"]),
            Object(Matching, "game/xactstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamefbsubwinfade.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardfile.cpp", cflags=cflags_game),
            Object(NonMatching, "game/menumctest.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F4F48_text",
                    "GGTJ01_01": "auto_03_800F6C8C_text",
                    "GGTP01": "auto_03_800F7794_text",
                }[config.version],
                source="game/xobjspidersmalleffectupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800FC970_text",
                    "GGTJ01_01": "auto_03_800FE6B4_text",
                    "GGTP01": "auto_03_800FF1C4_text",
                }[config.version],
                source="game/xobjspidersmallreaction.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800FF168_text",
                    "GGTJ01_01": "auto_03_80100EA8_text",
                    "GGTP01": "auto_03_801019D0_text",
                }[config.version],
                source="game/xobjspidersmallsetup.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800FE17C_text",
                    "GGTJ01_01": "auto_03_800FFEC0_text",
                    "GGTP01": "auto_03_801009E4_text",
                }[config.version],
                source="game/xobjspidersmallupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F5934_text",
                    "GGTJ01_01": "auto_03_800F7678_text",
                    "GGTP01": "auto_03_800F8180_text",
                }[config.version],
                source="game/xobjspidersmallchase.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800F8634_text",
                    "GGTJ01_01": "auto_03_800FA378_text",
                    "GGTP01": "auto_03_800FAE80_text",
                }[config.version],
                source="game/xobjspidersmallpatrol.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80100430_text",
                    "GGTJ01_01": "auto_03_80102170_text",
                    "GGTP01": "auto_03_80102C98_text",
                }[config.version],
                source="game/xobjspiderbossbehavior.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80103F54_text",
                    "GGTJ01_01": "auto_03_80105C94_text",
                    "GGTP01": "auto_03_801067C8_text",
                }[config.version],
                source="game/xobjspiderbosscombat.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8010535C_text",
                    "GGTJ01_01": "auto_03_8010709C_text",
                    "GGTP01": "auto_03_80107BE4_text",
                }[config.version],
                source="game/xobjspiderbosscommand.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80106088_text",
                    "GGTJ01_01": "auto_03_80107DC8_text",
                    "GGTP01": "auto_03_801088DC_text",
                }[config.version],
                source="game/xobjspiderbosssetup.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/xobjchrmenu.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_80097378_text",
                    "GGTJ01_01": "auto_03_80098DF8_text",
                    "GGTP01": "auto_03_80099524_text",
                }[config.version],
                source="game/xobjchrrings.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_8009B11C_text",
                    "GGTJ01_01": "auto_03_8009CBB0_text",
                    "GGTP01": "auto_03_8009D35C_text",
                }[config.version],
                source="game/octamenuupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/cursor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menuex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800CECFC_text",
                    "GGTJ01_01": "auto_03_800D0A94_text",
                    "GGTP01": "auto_03_800D135C_text",
                }[config.version],
                source="game/xactcarryupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xactlift.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D5190_text",
                    "GGTJ01_01": "auto_03_800D6F28_text",
                    "GGTP01": "auto_03_800D7860_text",
                }[config.version],
                source="game/xactflooranchor.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Equivalent, "game/xactpush.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xaction.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactradar.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjobjframe.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D0F4C_text",
                    "GGTJ01_01": "auto_03_800D2CE4_text",
                    "GGTP01": "auto_03_800D35AC_text",
                }[config.version],
                source="game/xactliftcontroller.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xactliftfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/params.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/playerstats.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/paramsinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/inventory.cpp"),
            Object(NonMatching, "game/inventoryadd.cpp"),
            Object(NonMatching, "game/infoscrnpoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/infoscrncounters.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrnpointmath.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjlight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdemo.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorlook.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallhit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjattachment.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjpopperanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xactliftpose.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameparticlecreate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xactliftiteminfo.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmallgrab.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspidersmallgrip.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmalltarget.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspiderarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbounds.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactladder.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800C7BC4_text",
                    "GGTJ01_01": "auto_03_800C995C_text",
                    "GGTP01": "auto_03_800CA224_text",
                }[config.version],
                source="game/xactladderupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xactliftjoint.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evtqueue.cpp"),
            Object(Matching, "game/memcardjob.cpp"),
            Object(Matching, "game/cjanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cjanimload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/logoinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cursorscale.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cxobjrotate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menucursor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menucursorupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/infoscrnhud.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/infoscrntimer.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamexobjquery.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoyread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/menusaveinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrparts.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800B31B8_text",
                    "GGTJ01_01": "auto_03_800B4ECC_text",
                    "GGTP01": "auto_03_800B5714_text",
                }[config.version],
                source="game/xobjchrbuttons.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800B5E34_text",
                    "GGTJ01_01": "auto_03_800B7CDC_text",
                    "GGTP01": "auto_03_800B83A4_text",
                }[config.version],
                source="game/xobjchrupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(Matching, "game/xobjactorse.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjsoundsfx.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjsound.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3se.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormamahead.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjennyhead.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortaohead.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortaofree.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapahead.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactorpapafree.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapapitch.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjhboxpart.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoyevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjhbox.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjdustflag.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjhboxcontact.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800DFFD4_text",
                    "GGTJ01_01": "auto_03_800E1D18_text",
                    "GGTP01": "auto_03_800E26A4_text",
                }[config.version],
                source="game/xobjhboxupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/xobjwireeff.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjplug.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D83CC_text",
                    "GGTJ01_01": "auto_03_800DA164_text",
                    "GGTP01": "auto_03_800DAA9C_text",
                }[config.version],
                source="game/xobjplugupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800D9B10_text",
                    "GGTJ01_01": "auto_03_800DB8A8_text",
                    "GGTP01": "auto_03_800DC1E0_text",
                }[config.version],
                source="game/xobjplugcordcollision.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(
                Equivalent,
                {
                    "GGTE01": "auto_03_800DA9E0_text",
                    "GGTJ01_01": "auto_03_800DC778_text",
                    "GGTP01": "auto_03_800DD0B0_text",
                }[config.version],
                source="game/xobjplugcordupdate.cpp",
                cflags=with_hsd_headers(cflags_game),
            ),
            Object(NonMatching, "game/cinterpolationeaseout.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationnone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationlinear.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationeaseoutdivide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseinoutinterpolation.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseoutinterpolation.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionareaex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/msg.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/msgdataformat.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjs.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionarea.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline noauto"]),
            Object(NonMatching, "game/ccameraactionmap2.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionchase.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(MatchingFor(PAL) or Equivalent, "game/ccameraactionevt.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ccameraactionscroll2.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/ccameraactioneye.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(MatchingFor(PAL) or Equivalent, "game/ccameraactionanim.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ccameraactionreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(MatchingFor(PAL), "game/ccameraactionscroll.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/ccameraactionsinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cameramapdistance.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cameraareaheight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cmotioncontrolcamera.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline noauto,deferred"]),
        ],
    },
    {
        "lib": "TRK_MINNOW_DOLPHIN",
        "mw_version": "GC/2.6",
        "cflags": cflags_trk,
        "padding": "small_sections",
        "progress_category": "runtime",
        "objects": [
            Object(Matching, "TRK_MINNOW_DOLPHIN/mainloop.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/nubevent.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/nubinit.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/msg.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/msgbuf.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/serpoll.c", extra_cflags=["-sdata 8"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/usr_put.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/dispatch.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/msghndlr.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/support.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mutex_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/notify.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/flush_cache.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mem_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targimpl.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targsupp.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mpc_7xx_603e.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/__exception.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/dolphin_trk.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/main_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/dolphin_trk_glue.c", has_inline_assembly=True),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targcont.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/target_options.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mslsupp.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/UDP_Stubs.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/ddh/main.c", extra_cflags=["-sdata 8"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/CircleBuffer.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/gdev/main.c", extra_cflags=["-sdata 8"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/MWTrace.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/MWCriticalSection_gc.cpp"),
        ],
    },
    {
        "lib": "Runtime.PPCEABI.H",
        "mw_version": "GC/2.6",
        "cflags": cflags_runtime,
        "padding": "small_sections",
        "progress_category": "runtime",
        "objects": [
            Object(Matching, "Runtime.PPCEABI.H/__va_arg.c"),
            Object(Matching, "Runtime.PPCEABI.H/global_destructor_chain.c"),
            Object(Matching, "Runtime.PPCEABI.H/delete.cpp", extra_cflags=["-Cpp_exceptions on"]),
            Object(Matching, "Runtime.PPCEABI.H/NMWException.cp", extra_cflags=["-Cpp_exceptions on"]),
            Object(Matching, "Runtime.PPCEABI.H/ptmf.c", has_inline_assembly=True),
            Object(Matching, "Runtime.PPCEABI.H/runtime.c", has_inline_assembly=True),
            Object(Matching, "Runtime.PPCEABI.H/__init_cpp_exceptions.cpp", has_inline_assembly=True),
            # Retail has 0x0255 in __unexpected's exception-table padding.
            Object(NonMatching, "Runtime.PPCEABI.H/Gecko_ExceptionPPC.cp", has_inline_assembly=True, extra_cflags=["-Cpp_exceptions on", "-RTTI on"]),
            Object(Matching, "Runtime.PPCEABI.H/GCN_mem_alloc.c"),
            Object(Matching, "Runtime.PPCEABI.H/__mem.c"),
        ],
    },
    # RELs need a separate copy without small-data addressing.
    {
        "lib": "Runtime.PPCEABI.H rels",
        "mw_version": "GC/2.6",
        "cflags": [*cflags_runtime, "-sdata 0", "-sdata2 0"],
        "progress_category": "runtime",
        "rels": True,
        "objects": [
            Object(Matching, "Runtime.PPCEABI.H/global_destructor_chain.c"),
        ],
    },
    {
        "lib": "MSL_C.PPCEABI.bare.H",
        "mw_version": "GC/2.6",
        "cflags": cflags_runtime,
        "padding": "small_sections",
        "progress_category": "runtime",
        "objects": [
            Object(Matching, "MSL_C.PPCEABI.bare.H/PPC_EABI/abort_exit.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/alloc.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/ansi_files.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/ansi_fp.c", extra_cflags=["-str pool"]),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/buffer_io.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/PPC_EABI/critical_regions.gamecube.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/ctype.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/direct_io.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/file_io.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/FILE_POS.C"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/mbstring.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/mem.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/mem_funcs.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/misc_io.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/printf.c", extra_cflags=["-str pool"]),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/qsort.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/rand.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/scanf.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/signal.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/string.c", extra_cflags=["-str pool"]),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/strtoul.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/wchar_io.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/PPC_EABI/uart_console_io_gcn.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_acos.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_asin.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_atan2.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_exp.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_fmod.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_log.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_pow.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_rem_pio2.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_cos.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_rem_pio2.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_sin.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_tan.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_atan.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_copysign.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_cos.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_floor.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_frexp.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_ldexp.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_modf.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_sin.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_tan.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_acos.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_asin.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_atan2.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_exp.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_fmod.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_log.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_pow.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_sqrt.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/PPC_EABI/math_ppc.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_sqrt.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/errno.c"),
            Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/float.c"),
        ],
    },
    DolphinLib(
        "OdemuExi2",
        [
            Object(Matching, "dolphin/OdemuExi2/DebuggerDriver.c", extra_cflags=["-inline deferred"]),
        ],
    ),
    DolphinLib(
        "exi",
        [
            Object(Matching, "dolphin/exi/EXIBios.c"),
            Object(Matching, "dolphin/exi/EXIUart.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "si",
        [
            Object(Matching, "dolphin/si/SIBios.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/si/SISamplingRate.c"),
        ],
    ),
    DolphinLib(
        "base",
        [
            Object(Matching, "dolphin/base/PPCArch.c", has_inline_assembly=True),
        ],
    ),
    DolphinLib(
        "db",
        [
            Object(Matching, "dolphin/db/db.c", has_inline_assembly=True),
        ],
    ),
    DolphinLib(
        "os",
        [
            Object(Matching, "dolphin/os/OS.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSAlarm.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSAlloc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSArena.c"),
            Object(Matching, "dolphin/os/OSAudioSystem.c"),
            Object(Matching, "dolphin/os/OSCache.c", has_inline_assembly=True),
            Object(Matching, "dolphin/os/OSContext.c", has_inline_assembly=True),
            Object(Matching, "dolphin/os/OSError.c"),
            Object(Matching, "dolphin/os/OSExec.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSFatal.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSFont.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSInterrupt.c", has_inline_assembly=True),
            Object(Matching, "dolphin/os/OSLink.c", cflags=cflags_sdk_2004, padding="small_data+data"),
            Object(Matching, "dolphin/os/OSMessage.c"),
            Object(Matching, "dolphin/os/OSMemory.c", has_inline_assembly=True),
            Object(Matching, "dolphin/os/OSMutex.c"),
            Object(Matching, "dolphin/os/OSReboot.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSReset.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSResetSW.c"),
            Object(Matching, "dolphin/os/OSRtc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSStopwatch.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSSync.c", has_inline_assembly=True),
            Object(Matching, "dolphin/os/OSThread.c"),
            Object(Matching, "dolphin/os/OSTime.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/__ppc_eabi_init.cpp", has_inline_assembly=True),
            Object(Matching, "dolphin/os/__start.c", has_inline_assembly=True),
        ],
    ),
    DolphinLib(
        "mtx",
        [
            Object(Matching, "dolphin/mtx/mtx.c", has_inline_assembly=True),
            Object(Matching, "dolphin/mtx/mtxvec.c", has_inline_assembly=True),
            Object(Matching, "dolphin/mtx/mtx44.c", has_inline_assembly=True),
            Object(Matching, "dolphin/mtx/vec.c", has_inline_assembly=True),
        ],
    ),
    DolphinLib(
        "dvd",
        [
            Object(Matching, "dolphin/dvd/dvdlow.c"),
            Object(Matching, "dolphin/dvd/dvdfs.c"),
            Object(Matching, "dolphin/dvd/dvd.c", cflags=cflags_sdk_2004, extra_cflags=["-char signed"]),
            Object(Matching, "dolphin/dvd/dvdqueue.c"),
            Object(Matching, "dolphin/dvd/dvderror.c"),
            Object(Matching, "dolphin/dvd/dvdidutils.c"),
            Object(Matching, "dolphin/dvd/dvdFatal.c", cflags=cflags_sdk_2004, extra_cflags=["-char signed"]),
            Object(Matching, "dolphin/dvd/fstload.c"),
        ],
    ),
    DolphinLib(
        "vi",
        [
            Object(Matching, "dolphin/vi/vi.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "pad",
        [
            Object(Matching, "dolphin/pad/Pad.c"),
        ],
    ),
    DolphinLib(
        "ai",
        [
            Object(Matching, "dolphin/ai/ai.c", has_inline_assembly=True),
        ],
    ),
    DolphinLib(
        "ar",
        [
            Object(Matching, "dolphin/ar/ar.c"),
            Object(Matching, "dolphin/ar/arq.c"),
        ],
    ),
    DolphinLib(
        "ax",
        [
            Object(Matching, "dolphin/ax/AX.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXAlloc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXAux.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXCL.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXOut.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXSPB.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXVPB.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXComp.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/DSPCode.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXProf.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "axfx",
        [
            Object(Matching, "dolphin/axfx/reverb_hi.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/reverb_std.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/chorus.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/delay.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/axfx.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "dsp",
        [
            Object(Matching, "dolphin/dsp/dsp.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/dsp/dsp_debug.c"),
            Object(Matching, "dolphin/dsp/dsp_task.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "card",
        [
            Object(Matching, "dolphin/card/CARDBios.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/card/CARDUnlock.c"),
            Object(Matching, "dolphin/card/CARDRdwr.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/card/CARDBlock.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/card/CARDDir.c"),
            Object(Matching, "dolphin/card/CARDCheck.c"),
            Object(Matching, "dolphin/card/CARDMount.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/card/CARDFormat.c"),
            Object(Matching, "dolphin/card/CARDOpen.c"),
            Object(Matching, "dolphin/card/CARDCreate.c"),
            Object(Matching, "dolphin/card/CARDRead.c"),
            Object(Matching, "dolphin/card/CARDWrite.c"),
            Object(Matching, "dolphin/card/CARDDelete.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/card/CARDStat.c"),
            Object(Matching, "dolphin/card/CARDNet.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "gx",
        [
            Object(Matching, "dolphin/gx/GXInit.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXFifo.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXAttr.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXMisc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXGeometry.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXFrameBuf.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXLight.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXTexture.c"),
            Object(Matching, "dolphin/gx/GXBump.c"),
            Object(Matching, "dolphin/gx/GXTev.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXPixel.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXDraw.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXDisplayList.c"),
            Object(Matching, "dolphin/gx/GXTransform.c", has_inline_assembly=True, cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXPerf.c"),
        ],
    ),
    DolphinLib(
        "arc",
        [
            Object(Matching, "dolphin/arc/arc.c"),
        ],
    ),
    DolphinLib(
        "amcstubs",
        [
            Object(Matching, "dolphin/amcstubs/AmcExi2Stubs.c"),
        ],
    ),
    DolphinLib(
        "odenotstub",
        [
            Object(Matching, "dolphin/odenotstub/odenotstub.c"),
        ],
    ),
    {
        "lib": "game part 2",
        "mw_version": "GC/2.6",
        "padding": "small_data",
        "cflags": cflags_game_eh,
        "progress_category": "game",
        "objects": [
            Object(NonMatching, "game/ut.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/uttextwidth.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/utparsehex.cpp", cflags=cflags_hsd_game),
            Object(NonMatching, "game/mem.cpp"),
            Object(NonMatching, "game/ccamera.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/clight.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/cshadow.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/cgs.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/cprimitive.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/cpadctor.cpp", cflags=cflags_hsd_game),
            Object(Matching, "game/cpadinput.cpp", cflags=cflags_hsd_game),
            Object(NonMatching, "game/cpad.cpp", cflags=cflags_hsd_game),
            Object(NonMatching, "game/cfont.cpp"),
            Object(NonMatching, "game/cfile.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/ctpl.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/cobj.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/ctrigon.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/ctoon.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/fbeffect.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/cparticle.cpp", cflags=cflags_hsd_game),
            Object(Matching, "game/cmodule.cpp"),
            Object(Matching, "game/ccard.cpp"),
            Object(Matching, "game/cmovie.cpp", extra_cflags=["-inline auto,deferred"]),
        ],
    },
    {
        "lib": "sysdolphin (game built)",
        "mw_version": "GC/2.6",
        "cflags": cflags_hsd_game,
        "padding": "small_data",
        "progress_category": "hsd",
        "objects": [
            Object(Matching, "sysdolphin/baselib/state.c", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "sysdolphin/baselib/shadow.c", extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "sysdolphin/baselib/pobj.c", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "sysdolphin/baselib/tobj.c", extra_cflags=["-inline auto,deferred"], padding="small_data+rodata"),
            Object(NonMatching, "sysdolphin/baselib/psdisp.c", extra_cflags=["-inline auto,deferred"]),
        ],
    },
    {
        "lib": "thp player (game built)",
        "mw_version": "GC/2.6",
        "cflags": cflags_game_eh,
        "padding": "small_data",
        "progress_category": "game",
        "objects": [
            Object(Matching, "game/THPSimple.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/THPDraw.cpp", extra_cflags=["-inline auto,deferred"]),
        ],
    },
    {
        "lib": "sysdolphin",
        "mw_version": "GC/2.6",
        "cflags": cflags_hsd,
        "padding": "small_data",
        "progress_category": "hsd",
        "objects": [
            Object(Matching, "sysdolphin/baselib/dobj.c"),
            Object(Matching, "sysdolphin/baselib/tev.c"),
            Object(Matching, "sysdolphin/baselib/mobj.c"),
            Object(Matching, "sysdolphin/baselib/aobj.c", padding="small_data+data"),
            Object(NonMatching, "sysdolphin/baselib/lobj.c"),
            Object(Matching, "sysdolphin/baselib/cobj.c"),
            Object(Matching, "sysdolphin/baselib/fobj.c", padding="small_data+data"),
            Object(NonMatching, "sysdolphin/baselib/jobj.c"),
            Object(Matching, "sysdolphin/baselib/displayfunc.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/initialize.c"),
            Object(NonMatching, "sysdolphin/baselib/video.c"),
            Object(Matching, "sysdolphin/baselib/controller.c"),
            Object(Matching, "sysdolphin/baselib/rumble.c"),
            Object(Matching, "sysdolphin/baselib/spline.c"),
            Object(NonMatching, "sysdolphin/baselib/mtx.c"),
            Object(Matching, "sysdolphin/baselib/util.c"),
            Object(Matching, "sysdolphin/baselib/objalloc.c"),
            Object(Matching, "sysdolphin/baselib/robj.c"),
            Object(Matching, "sysdolphin/baselib/id.c"),
            Object(Matching, "sysdolphin/baselib/wobj.c"),
            Object(Matching, "sysdolphin/baselib/fog.c"),
            Object(Matching, "sysdolphin/baselib/perf.c"),
            Object(Matching, "sysdolphin/baselib/list.c"),
            Object(Matching, "sysdolphin/baselib/object.c"),
            Object(Matching, "sysdolphin/baselib/quatlib.c"),
            Object(Matching, "sysdolphin/baselib/memory.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/archive.c"),
            Object(Matching, "sysdolphin/baselib/random.c"),
            Object(Matching, "sysdolphin/baselib/bytecode.c"),
            Object(Matching, "sysdolphin/baselib/class.c"),
            Object(Matching, "sysdolphin/baselib/hash.c"),
            Object(NonMatching, "sysdolphin/baselib/texp.c"),
            Object(Matching, "sysdolphin/baselib/texpdag.c"),
            Object(Matching, "sysdolphin/baselib/texpopt.c"),
            Object(Matching, "sysdolphin/baselib/debug.c", has_inline_assembly=True, padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/particle.c"),
            Object(NonMatching, "sysdolphin/baselib/particlecleanup.c"),
            Object(NonMatching, "sysdolphin/baselib/psinterpret.c"),
            Object(NonMatching, "sysdolphin/baselib/generator.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/psdisptev.c"),
            Object(Matching, "sysdolphin/baselib/psappsrt.c"),
            Object(Matching, "sysdolphin/baselib/pslist.c"),
            Object(NonMatching, "sysdolphin/baselib/axdriver.c"),
            Object(Matching, "sysdolphin/baselib/devcom.c"),
            Object(Matching, "sysdolphin/baselib/dvdsche.c"),
            Object(Matching, "sysdolphin/baselib/synthaudio.c"),
            Object(NonMatching, "sysdolphin/baselib/synth.c"),
        ],
    },
    DolphinLib(
        "mic",
        [
            Object(Matching, "dolphin/mic/mic.c"),
            Object(Matching, "dolphin/mic/m2s.c"),
        ],
    ),
    DolphinLib(
        "thp",
        [
            Object(Matching, "dolphin/thp/THPDec.c", has_inline_assembly=True),
            Object(Matching, "dolphin/thp/THPAudio.c"),
        ],
    ),
    Rel(
        "rel",
        [
            Object(Matching, "rel/module.c"),
        ],
    ),
    {
        "lib": "rel game",
        "mw_version": "GC/2.6",
        "cflags": with_hsd_headers(cflags_rel),
        "progress_category": "rels",
        "objects": [
            Object(Matching, "rel/ahk/ahk.cpp"),
            Object(Matching, "rel/hori/hori.cpp"),
            Object(NonMatching, "rel/shun/shun.cpp"),
            Object(Matching, "rel/fafa.cpp"),
            Object(NonMatching, "rel/stage01/hamburg.cpp"),
            Object(NonMatching, "rel/ana.cpp"),
            Object(NonMatching, "rel/stage02/fighter.cpp"),
            Object(Matching, "rel/stage02/timer.cpp", cflags=with_hsd_headers(cflags_rel)),
            Object(Matching, "rel/stage02/carcommands.cpp"),
            Object(NonMatching, "rel/stage02/rouka.cpp"),
            Object(NonMatching, "rel/stage03/decapanel.cpp"),
            Object(Matching, "rel/stage04/jenny.cpp"),
            Object(NonMatching, "rel/trash.cpp"),
            Object(Matching, "rel/stage06/parent.cpp"),
            Object(Matching, "rel/stage07/camerahidelist.cpp", cflags=with_hsd_headers(cflags_rel)),
            Object(NonMatching, "rel/stage07/living.cpp"),
            Object(Matching, "rel/stage08/stage08.cpp"),
            Object(NonMatching, "rel/stage09/ambient.cpp"),
            Object(Matching, "rel/stage11/haisui.cpp"),
            Object(Matching, "rel/stage16/ufo.cpp"),
            Object(Matching, "rel/stage17/stage17.cpp"),
            Object(Matching, "rel/stage18/kako.cpp"),
            Object(Matching, "rel/stage20/stage20.cpp"),
        ],
    },
]


# Optional callback to adjust link order. This can be used to add, remove, or reorder objects.
# This is called once per module, with the module ID and the current link order.
#
# For example, this adds "dummy.c" to the end of the DOL link order if configured with --non-matching.
# "dummy.c" *must* be configured as a Matching (or Equivalent) object in order to be linked.
def link_order_callback(module_id: int, objects: List[str]) -> List[str]:
    # Don't modify the link order for matching builds
    if not config.non_matching:
        return objects
    if module_id == 0:  # DOL
        return objects + ["dummy.c"]
    return objects


# Uncomment to enable the link order callback.
# config.link_order_callback = link_order_callback


# Optional extra categories for progress tracking
# Adjust as desired for your project
config.progress_categories = [
    ProgressCategory("game", "Game Code"),
    ProgressCategory("sdk", "SDK Code"),
    ProgressCategory("hsd", "HSD Code"),
    ProgressCategory("runtime", "Runtime Code"),
]
# Empty categories report 100%.
if any(lib.get("progress_category") == "rels" for lib in config.libs):
    config.progress_categories.append(ProgressCategory("rels", "REL Code"))
config.progress_each_module = args.verbose
config.progress_use_fancy = True
config.progress_code_fancy_frac = 1000
config.progress_code_fancy_item = "Happy Points"
config.progress_data_fancy_frac = 100
config.progress_data_fancy_item = "Utilibots"
# Optional extra arguments to `objdiff-cli report generate`
config.progress_report_args = [
    # Marks relocations as mismatching if the target value is different
    # Default is "functionRelocDiffs=none", which is most lenient
    # "--config functionRelocDiffs=data_value",
]


def append_treemap_step(config: ProjectConfig) -> None:
    # Reports are added after custom project steps.
    report = (config.out_path() / "report.json").as_posix()
    page = (config.build_dir / "treemap.html").as_posix()
    with open("build.ninja", "a", encoding="utf-8") as f:
        f.write(
            "\n# Local treemap page\n"
            "rule treemap\n"
            f"  command = $python tools/treemap.py --version {config.version} --report $in -o $out\n"
            "  description = TREEMAP $out\n"
            f"build {page}: treemap {report} | tools/treemap.py tools/treemap_layout.py tools/treemap_template.html\n"
            f"default {page}\n"
        )


if args.mode == "configure":
    # Write build.ninja and objdiff.json
    generate_build(config)
    append_treemap_step(config)
elif args.mode == "progress":
    # Print progress information
    calculate_progress(config)
else:
    sys.exit("Unknown mode: " + args.mode)
