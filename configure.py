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
import json
import shlex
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
from tools.versions import CONFIGURE_ARGS_PREFIX

# Game versions
DEFAULT_VERSION = 0
VERSIONS = [
    "GGTE01",  # USA rev 0
    "GGTJ01_01",  # Japan rev 1
    "GGTP01",  # Europe
    "R24J01",  # Wii, Japan rev 0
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
    "--text-dol",
    metavar="DOL",
    type=Path,
    help="R24J01: read the displayed text from this main.dol, e.g. a translation's (needs --non-matching)",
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
wii = config.version == "R24J01"
if args.text_dol and not (wii and args.non_matching):
    # the text then differs from retail, so nothing built with it can match
    parser.error("--text-dol needs --version R24J01 and --non-matching")
if args.text_dol and shlex.quote(args.text_dol.as_posix()) != args.text_dol.as_posix():
    # ninja reruns configure.py with its arguments unquoted
    parser.error("--text-dol: copy the file to a path without spaces or shell characters, such as orig/R24J01/text.dol")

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
config.reconfig_deps = [Path("tools/versions.py")]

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

Matching = True                   # Link the verified source object
NonMatching = False               # Use the extracted object in the matching build
Equivalent = config.non_matching  # Object should be linked when configured with --non-matching


# Object is only matching for specific versions
def MatchingFor(*versions):
    return config.version in versions


def EquivalentFor(*versions):
    return config.non_matching and config.version in versions


config.warn_missing_config = False
config.warn_missing_source = False
# Game units with hand-written vtable stores or compiler-generated lifetime
# helpers use extracted objects until those routines are expressed in C++.
config.libs = [
    {
        "lib": "game part 1",
        "mw_version": "GC/2.6",
        "cflags": cflags_game,
        "padding": "small_sections",
        "progress_category": "game",
        "objects": [
            Object(NonMatching, "game/game.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccamera.cpp", source="game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecstopwatch.cpp", source="game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gametitle.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamemenuex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamemenucursor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecfile.cpp", source="game/cobjarchivector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecgenerator.cpp", source="game/logodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecobjarchive.cpp", source="game/cobjarchivector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamecmsg.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gameccameraactions.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameccameraactions_tail.cpp"),
            Object(NonMatching, "game/cmotioncontrolcamera_vtable.cpp"),
            Object(NonMatching, "game/ccameraactions_vtable.cpp"),
            Object(NonMatching, "game/ccameraactionarea_vtable.cpp"),
            Object(NonMatching, "game/ccameraactionmap_vtable.cpp"),
            Object(NonMatching, "game/ccameraactionreset_vtable.cpp"),
            Object(Matching, "game/gameinterval.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/stagemicrophone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/micaudio.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamemicrophone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamemovie.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cgame.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameobjupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamexobjshadow.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamexobjdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamemirrorfloor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameclightset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gameccameraset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamereset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gameupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cmenuopen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamedrawlists.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecamarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameobjsetup.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecoordinfo.cpp", source="game/xobjfreedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecounter.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamestart.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameccameraview.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gameinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameptcllink.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbsubwincam.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameccameraproj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbsubwin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamefbsubwinfade.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamefbmirror.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gamemain.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gameosreport.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cinterpolationnone.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationnone_vtable.cpp"),
            Object(NonMatching, "game/cvectornoneinterpolation_vtable.cpp"),
            Object(Equivalent, "game/ccameraactionareaexmdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/ccameraactionareaexm.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cinterfacecameraaction.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterfacevectorinterpolation_rtti.cpp"),
            Object(NonMatching, "game/cinterfacecameraaction_vtables.cpp"),
            Object(NonMatching, "game/cinterpolationlinear_vtable.cpp"),
            Object(Equivalent, "game/cinterpolationeaseoutdivide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvectoreaseoutdivideinterpolation_vtable.cpp"),
            Object(NonMatching, "game/cinterpolationeaseoutdivide_vtable.cpp"),
            Object(Matching, "game/cinterpolationlinearupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cinterfaceactiondtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameramementodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cmsgdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cjobj.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cshadowdtor.cpp", source="game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cscrnwipecircle_rtti.cpp"),
            Object(NonMatching, "game/cscrnwipe_rtti.cpp"),
            Object(NonMatching, "game/cfboutline_rtti.cpp"),
            Object(Equivalent, "game/cscrnwipecircledtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cfboutlinedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cfbtexeff_vtable.cpp"),
            Object(NonMatching, "game/fbsubwin_vtable.cpp"),
            Object(NonMatching, "game/fbmirror_vtable.cpp"),
            Object(Equivalent, "game/cfbtexeffvirt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/logodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjsdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cevtdtor.cpp", source="game/xobjfreedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/csounddtor.cpp"),
            Object(Equivalent, "game/xsounddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/csound_vtable.cpp"),
            Object(NonMatching, "game/xsound_vtable.cpp"),
            Object(NonMatching, "game/cjointrot_vtable.cpp"),
            Object(NonMatching, "game/params_vtable.cpp"),
            Object(NonMatching, "game/xpad_vtable.cpp"),
            Object(NonMatching, "game/xobjsound_vtable.cpp"),
            Object(NonMatching, "game/memcard_vtable.cpp"),
            Object(NonMatching, "game/cgenerator_vtable.cpp"),
            Object(Equivalent, "game/memcarddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cmoviedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/gamecbaselight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cthread_vtable.cpp"),
            Object(NonMatching, "game/arprecache_vtable.cpp"),
            Object(NonMatching, "game/arcacheinfo_vtable.cpp"),
            Object(NonMatching, "game/cmovie_vtable.cpp"),
            Object(NonMatching, "game/ctrigon_vtable.cpp"),
            Object(NonMatching, "game/xobjactor3_vtable.cpp"),
            Object(Equivalent, "game/cthread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/fbmirrorexpool.cpp", source="game/cgameinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/fbmirrorexdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/arcacheinfodtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cgamector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cmsgcursorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cursorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjctor.cpp", source="game/cursorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cjanimdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjanim_vtable.cpp"),
            Object(Equivalent, "game/cjarchivedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cxobjintpctor.cpp"),
            Object(Matching, "game/cobjarchivector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cvecctor.cpp"),
            Object(Equivalent, "game/cgeneratorctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cfilector.cpp"),
            Object(NonMatching, "game/menuex_vtable.cpp"),
            Object(NonMatching, "game/menucursor_vtable.cpp"),
            Object(NonMatching, "game/cmsg_vtable.cpp"),
            Object(NonMatching, "game/drsmenu_vtable.cpp"),
            Object(NonMatching, "game/atcmenu_vtables.cpp"),
            Object(Matching, "game/menuexctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/titlector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/clightctor.cpp", source="game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cscrnwipedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cbasector.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            # CGs generates these member constructors and destructors.
            Object(NonMatching, "game/cprimitivedtor.cpp", source="game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cspritedtor.cpp", source="game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ctiledtor.cpp", source="game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cgschannelctor.cpp", source="game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gamecgschan.cpp", source="game/cgsctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/fbmirrorex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/progressive.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cfiletextdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/gxa.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/sound.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/screenwipe.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/gxb.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/titlescreen.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/stg.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/menu_cleanup.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/infoscrn.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/stage_data.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/stage_defaults.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/stage_tables.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cjanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/cjanimarchive.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjfloor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/obja.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjmaterial.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjwalk.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjinitialize.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjmapdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ctrigondtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/obja_map.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/drsmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/octamenureset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/efftrail.cpp", cflags=with_hsd_headers(cflags_game)),
            *([Object(Matching, "game/xobjmatcolor.cpp", cflags=with_hsd_headers(cflags_game))]
              if config.version != JP else []),
            Object(NonMatching, "game/obja_chr.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/playerframeevents.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/obja_chr_late.cpp", source="game/obja_chr.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactradar.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactpopper.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactcopter.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xacttumbleanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xacttumble.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xactpushobject.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactpush.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactrope.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactladderanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/objb_act_motion.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xacthang.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactliftcontacts.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/objb_act.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactliftanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/objb_act_helpers.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactlift.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/objb_attach.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjradarinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjpopper.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/objb_plug.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugrelease.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/objb_sound.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoin.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjletickerdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/objb_leticker.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjletickerview.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/objb_leticker_tail.cpp", source="game/objb_leticker.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionleticker.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/objb_army.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspider.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmall.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspidersmallstate2.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjspidersmall_tail.cpp", source="game/xobjspidersmall.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossdraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactorstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactorconstants.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossdata.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardrestore.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardcapture.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardbanner.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrjointrot.cpp", cflags=with_hsd_headers(cflags_game)),
            *([Object(Matching, "game/oxmenumarkdtor.cpp", cflags=with_hsd_headers(cflags_game))]
              if config.version != JP else []),
            Object(NonMatching, "game/cgameinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactor3dtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3ptcl.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3panel.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactor3draw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactor3update.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactor3release.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/scrc.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoystate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoydtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoycmd.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortoy.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactortoybehavior.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cjobjattach.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactortoydraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactortoyread.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorjenny.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormama.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjactormamaupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/mamadrop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/mamareset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactormamahide.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorpapa.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactortao.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactordeca.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(MatchingFor(US, PAL) or EquivalentFor(JP), "game/ccameraactionareaexinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/infopointinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjflagsinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactordtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjreadanmdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/ccameraactionareaexdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/infopointdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/atcmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xpaddtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cptcldtor.cpp", source="game/xactpoppershotdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordpointctor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspidersmallinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjflagsdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjcoindtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjfreedtor.cpp", cflags=with_hsd_headers(cflags_game)),
            # The generated vtable still needs a split that preserves the class's section order.
            Object(NonMatching, "game/xobjspiderbossdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xactpoppershotdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjattachmentdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjcameradtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjlightdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/oxmenudtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjhboxdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordpointdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugcorddraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugcord.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xactioninit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdustevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardheader.cpp", cflags=cflags_game),
            Object(Equivalent, "game/memcardload.cpp", cflags=cflags_game),
            Object(Equivalent, "game/memcardscan.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/memcardscan_format.cpp"),
            Object(NonMatching, "game/memcardscan_buffer.cpp"),
            Object(NonMatching, "game/memcardpreview_buffers.cpp"),
            Object(Equivalent, "game/xobjchratcanim.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/playerattachmentpaths.cpp"),
            Object(Equivalent, "game/xobjspiderbossstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjflagsclear.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjcoinparam.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/titlestates.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossinit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactor3init.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossgetup.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugnodedraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfloorheight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugcordreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardpos.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoinfall.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdustpad.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugnode.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchritem.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/fbsubwindraw.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(MatchingFor(JP) or Equivalent, "game/msgdataformat.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardreadstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardwritestate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjcurrentedge.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrplacement.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrresetstate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/plugcordcollision.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfreeupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjcoinupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossattack.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactorground.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrsuit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardcheck.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrrestore.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjplugnodes.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjdust.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjfree.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjdustbillboard.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardformat.cpp", cflags=cflags_game),
            Object(NonMatching, "game/xobjfreeevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjreadwait.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/memcardread.cpp", cflags=cflags_game),
            Object(Equivalent, "game/xobjspiderbosshit.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardscanjob.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossse.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossconstants.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossstates34.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrstop.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjspiderbossload.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/xobjplugcordend.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactorupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardfile.cpp", cflags=cflags_game),
            Object(Matching, "game/xaction.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/params.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/inventory.cpp"),
            Object(Equivalent, "game/xobjcamera.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjlight.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjactorlook.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Matching, "game/memcardjob.cpp"),
            Object(Matching, "game/xobjactorse.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(NonMatching, "game/xobjhboxpart.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjhbox.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cinterpolationeaseout.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/cinterpolationeaseout_dtors.cpp"),
            Object(NonMatching, "game/cinterpolationeaseout_rtti.cpp"),
            Object(Equivalent, "game/cameraareadebug.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionareaex.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cameraareagroups.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/cameraareaentries.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evt.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/evt_schedule.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/evt_init.cpp"),
            Object(NonMatching, "game/msg.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjs.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionarea.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionmap2.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionchase.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ccameraactionevt.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"], padding="small_data+rodata"),
            Object(Equivalent, "game/ccameraactionscroll2.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ccameraactioneye.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/ccameraactionanim.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ccameraactionreset.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/ccameraactionscroll.cpp", cflags=with_hsd_headers(cflags_game), extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cmotioncontrolcamera.cpp", cflags=with_hsd_headers(cflags_game)),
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
            # The C source prints characters literally through the variadic API.
            Object(Equivalent, "TRK_MINNOW_DOLPHIN/usr_put.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/dispatch.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/msghndlr.c"),
            Object(Equivalent, "TRK_MINNOW_DOLPHIN/support.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mutex_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/notify.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/flush_cache.s", add_to_all=False),
            Object(Equivalent, "TRK_MINNOW_DOLPHIN/mem_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/trk_target_context.s", add_to_all=False,
                   extra_as_implicit=["include/sdk/private/trk/state.inc"]),
            # Splitting out the context code changes MWCC's BSS symbol order.
            Object(Equivalent, "TRK_MINNOW_DOLPHIN/targimpl.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/targsupp.s", add_to_all=False),
            Object(Matching, "TRK_MINNOW_DOLPHIN/mpc_7xx_603e.s", add_to_all=False,
                   extra_as_implicit=["include/sdk/private/trk/state.inc"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/__exception.s", add_to_all=False),
            Object(Matching, "TRK_MINNOW_DOLPHIN/trk_boot.s", add_to_all=False,
                   extra_as_implicit=["include/sdk/private/trk/state.inc"]),
            Object(Equivalent, "TRK_MINNOW_DOLPHIN/dolphin_trk.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/main_TRK.c"),
            Object(Matching, "TRK_MINNOW_DOLPHIN/trk_context_load.s", add_to_all=False,
                   extra_as_implicit=["include/sdk/private/os/exception_context.inc"]),
            Object(Matching, "TRK_MINNOW_DOLPHIN/dolphin_trk_glue.c"),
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
            Object(Equivalent, "Runtime.PPCEABI.H/ptmf.c"),
            Object(Equivalent, "Runtime.PPCEABI.H/ptmf_call.s", add_to_all=False),
            Object(Equivalent, "Runtime.PPCEABI.H/runtime.s", add_to_all=False),
            Object(Equivalent, "Runtime.PPCEABI.H/get_sda2_base.s", add_to_all=False),
            Object(Matching, "Runtime.PPCEABI.H/__init_cpp_exceptions.cpp"),
            Object(Equivalent, "Runtime.PPCEABI.H/gecko_exception_context.s", add_to_all=False),
            Object(Equivalent, "Runtime.PPCEABI.H/Gecko_ExceptionPPC.cp", extra_cflags=["-Cpp_exceptions on", "-RTTI on"]),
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
            Object(Matching, "dolphin/OdemuExi2/DebuggerTransport.c", extra_cflags=["-inline deferred"]),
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
            Object(Matching, "dolphin/base/ppc_registers.s", add_to_all=False),
            Object(Matching, "dolphin/base/PPCArch.c"),
            Object(Matching, "dolphin/base/ppc_fp_mode.s", add_to_all=False),
            Object(Equivalent, "dolphin/base/ppc_register_helpers.s", add_to_all=False),
        ],
    ),
    DolphinLib(
        "db",
        [
            Object(Matching, "dolphin/db/db_exception.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/db/db_exception_entry.s", add_to_all=False),
            Object(Matching, "dolphin/db/db.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "os",
        [
            # The retail units interleave the C code and hardware exception entry points.
            Object(Equivalent, "dolphin/os/OS.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/OSAlarm.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/os_boot_fpu.s", add_to_all=False),
            Object(
                Equivalent,
                "dolphin/os/os_exception_vectors.s",
                add_to_all=False,
                extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
            ),
            Object(Matching, "dolphin/os/OSAlloc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSArena.c"),
            # The C code preserves DSP mailbox access order with a smaller stack frame.
            Object(Equivalent, "dolphin/os/OSAudioSystem.c"),
            Object(Matching, "dolphin/os/os_cache_lines.s", add_to_all=False),
            Object(
                Equivalent,
                "dolphin/os/os_cache_helpers.s",
                source="dolphin/os/os_cache_lines.s",
                extra_asflags=["--defsym OS_CACHE_HELPERS_ONLY=1"],
                add_to_all=False,
            ),
            Object(Equivalent, "dolphin/os/OSLockedCache.c"),
            Object(Equivalent, "dolphin/os/os_locked_cache.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/OSCache.c"),
            Object(Equivalent, "dolphin/os/OSContext.c"),
            Object(
                Equivalent,
                "dolphin/os/os_context_switch.s",
                add_to_all=False,
                extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
            ),
            Object(
                Equivalent,
                "dolphin/os/os_fpu_context.s",
                add_to_all=False,
                extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
            ),
            Object(Matching, "dolphin/os/OSError.c"),
            Object(Equivalent, "dolphin/os/OSExec.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/os_exec_run.s", add_to_all=False),
            Object(Matching, "dolphin/os/OSFatal.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSFont.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/os_interrupt_mask.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/OSInterrupt.c"),
            Object(
                Matching,
                "dolphin/os/os_interrupt_entry.s",
                add_to_all=False,
                extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
            ),
            Object(Matching, "dolphin/os/OSLink.c", cflags=cflags_sdk_2004, padding="small_data+data"),
            Object(Matching, "dolphin/os/OSLinkNotify.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSMessage.c"),
            Object(Equivalent, "dolphin/os/OSMemory.c"),
            Object(Matching, "dolphin/os/os_memory_mapping.s", add_to_all=False),
            Object(NonMatching, "dolphin/os/OSMemory_protection.c"),
            Object(Matching, "dolphin/os/OSMutex.c"),
            Object(Matching, "dolphin/os/OSReboot.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/OSReset.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/os_hot_reset.s", add_to_all=False),
            Object(Matching, "dolphin/os/OSResetSW.c"),
            Object(Matching, "dolphin/os/OSRtc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/OSStopwatch.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/os/os_syscall_vector.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/OSSync.c"),
            Object(Equivalent, "dolphin/os/OSThread.c"),
            Object(Matching, "dolphin/os/os_timebase.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/OSTime.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/os/os_timebase_write.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/os_fast_cast.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/os_boot_hardware.s", add_to_all=False),
            Object(Equivalent, "dolphin/os/__ppc_eabi_init.cpp"),
            Object(Equivalent, "dolphin/os/__start.c"),
            Object(Equivalent, "dolphin/os/os_start.s", add_to_all=False),
        ],
    ),
    DolphinLib(
        "mtx",
        [
            # The C rotation wrappers separate three runs of Gekko paired-single code.
            Object(
                Matching,
                "dolphin/mtx/mtx_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym MTX_PAIRED_SECTION=0"],
            ),
            Object(Equivalent, "dolphin/mtx/mtx.c"),
            Object(
                Matching,
                "dolphin/mtx/mtx_paired_rotation.s",
                source="dolphin/mtx/mtx_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym MTX_PAIRED_SECTION=1"],
            ),
            Object(Equivalent, "dolphin/mtx/mtx_rot_axis.c"),
            Object(
                Matching,
                "dolphin/mtx/mtx_paired_affine.s",
                source="dolphin/mtx/mtx_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym MTX_PAIRED_SECTION=2"],
            ),
            Object(Equivalent, "dolphin/mtx/mtx_view.c"),
            Object(Equivalent, "dolphin/mtx/mtxvec.c"),
            Object(Matching, "dolphin/mtx/mtx44.c"),
            # Two C routines sit between the three runs of paired-single code.
            Object(
                Matching,
                "dolphin/mtx/vec_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym VEC_PAIRED_SECTION=0"],
            ),
            Object(Matching, "dolphin/mtx/vec.c"),
            Object(
                Matching,
                "dolphin/mtx/vec_paired_cross.s",
                source="dolphin/mtx/vec_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym VEC_PAIRED_SECTION=1"],
            ),
            Object(Equivalent, "dolphin/mtx/vec_reflect.c"),
            Object(
                Matching,
                "dolphin/mtx/vec_paired_distance.s",
                source="dolphin/mtx/vec_paired.s",
                add_to_all=False,
                extra_asflags=["--defsym VEC_PAIRED_SECTION=2"],
            ),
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
            Object(Matching, "dolphin/dvd/dvderrorcode.c"),
            Object(Matching, "dolphin/dvd/dvdidutils.c"),
            Object(Matching, "dolphin/dvd/dvdFatal.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/dvd/fstload.c", cflags=cflags_sdk_2004, extra_cflags=["-char signed"]),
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
            Object(Equivalent, "dolphin/ai/ai.c"),
            Object(Equivalent, "dolphin/ai/ai_callback_stack.s", add_to_all=False),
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
            Object(Equivalent, "dolphin/ax/AXSPB.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/ax/AXVPB.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXComp.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/DSPCode.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/ax/AXProf.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "axfx",
        [
            Object(Equivalent, "dolphin/axfx/reverb_hi.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/axfx/reverb_std.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/axfx/chorus.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/delay.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/axfx/axfx.c", cflags=cflags_sdk_2004),
        ],
    ),
    DolphinLib(
        "dsp",
        [
            Object(Matching, "dolphin/dsp/dsp.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/dsp/dsp_debug.c"),
            Object(Equivalent, "dolphin/dsp/dsp_task.c", cflags=cflags_sdk_2004),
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
            Object(Equivalent, "dolphin/gx/GXInit.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXFifo.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXAttr.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXMisc.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXGeometry.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXFrameBuf.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/gx/GXLight.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXTexture.c"),
            Object(Matching, "dolphin/gx/GXTextureState.c"),
            Object(Matching, "dolphin/gx/GXBump.c"),
            Object(Equivalent, "dolphin/gx/GXTev.c", cflags=cflags_sdk_2004),
            Object(Equivalent, "dolphin/gx/GXPixel.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXDraw.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXDisplayList.c"),
            Object(Equivalent, "dolphin/gx/GXTransform.c", cflags=cflags_sdk_2004),
            Object(Matching, "dolphin/gx/GXPerf.c"),
        ],
    ),
    DolphinLib(
        "arc",
        [
            Object(Equivalent, "dolphin/arc/arc.c"),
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
            Object(Equivalent, "game/ut.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/mem.cpp"),
            Object(Equivalent, "game/ccamera.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/clight.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/cshadow.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cgs.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cgsprimitive.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cgsinit.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cgsstate.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cprimitive.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/cpad.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/cfont.cpp"),
            Object(Equivalent, "game/cfile.cpp"),
            Object(NonMatching, "game/cfilearchivedtor.cpp", source="game/cfile.cpp"),
            Object(Equivalent, "game/ctpl.cpp"),
            Object(NonMatching, "game/ctpldtor.cpp", source="game/ctpl.cpp"),
            Object(NonMatching, "game/cobj.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/ctrigon.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Matching, "game/ctoon.cpp", cflags=cflags_hsd_game, extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "game/fbeffect.cpp", extra_cflags=["-inline auto,deferred"]),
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
            Object(Equivalent, "sysdolphin/baselib/shadow.c", extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "sysdolphin/baselib/pobj.c", extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "sysdolphin/baselib/tobj.c", extra_cflags=["-inline auto,deferred"], padding="small_data+rodata"),
            Object(Equivalent, "sysdolphin/baselib/psdisp.c", extra_cflags=["-inline auto,deferred"]),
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
            Object(Equivalent, "game/xobjhboxupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/plugcordsimulation.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrsuitjoints.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(NonMatching, "game/xobjchrdtor.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactorjointupdate.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/plugcordpoints.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjspiderbossplacement.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/plugcordpush.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrattachmentchange.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjactorevent.cpp", cflags=with_hsd_headers(cflags_game)),
            Object(Equivalent, "game/xobjchrdisplay.cpp", cflags=with_hsd_headers(cflags_game)),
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
            # Retail retains unused diagnostics alongside the class initializer.
            Object(Equivalent, "sysdolphin/baselib/dobj_class.c"),
            Object(Equivalent, "sysdolphin/baselib/tev.c"),
            Object(Equivalent, "sysdolphin/baselib/mobj.c"),
            Object(Matching, "sysdolphin/baselib/aobj.c", padding="small_data+data"),
            Object(Equivalent, "sysdolphin/baselib/lobj.c"),
            Object(Equivalent, "sysdolphin/baselib/cobj.c"),
            Object(Matching, "sysdolphin/baselib/fobj.c", padding="small_data+data"),
            Object(Equivalent, "sysdolphin/baselib/jobj.c"),
            Object(Matching, "sysdolphin/baselib/displayfunc.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/initialize.c"),
            Object(Equivalent, "sysdolphin/baselib/video.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/controller.c"),
            Object(Matching, "sysdolphin/baselib/rumble.c"),
            Object(Matching, "sysdolphin/baselib/spline.c"),
            Object(Matching, "sysdolphin/baselib/mtx.c"),
            Object(Matching, "sysdolphin/baselib/util.c"),
            Object(Matching, "sysdolphin/baselib/objalloc.c"),
            Object(Equivalent, "sysdolphin/baselib/robj.c"),
            Object(Matching, "sysdolphin/baselib/id.c"),
            Object(Matching, "sysdolphin/baselib/wobj.c"),
            Object(Matching, "sysdolphin/baselib/fog.c"),
            Object(Matching, "sysdolphin/baselib/perf.c"),
            Object(Matching, "sysdolphin/baselib/list.c"),
            Object(Matching, "sysdolphin/baselib/object.c"),
            Object(Equivalent, "sysdolphin/baselib/quatlib.c"),
            Object(Matching, "sysdolphin/baselib/memory.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/archive.c"),
            Object(Matching, "sysdolphin/baselib/random.c"),
            Object(Equivalent, "sysdolphin/baselib/bytecode.c"),
            Object(Equivalent, "sysdolphin/baselib/class.c"),
            Object(Matching, "sysdolphin/baselib/hash.c"),
            # TExp2TevDesc still differs in register allocation.
            Object(Equivalent, "sysdolphin/baselib/texp.c"),
            Object(Matching, "sysdolphin/baselib/texpdag.c"),
            Object(Equivalent, "sysdolphin/baselib/texpopt.c"),
            # Keep the hardware snapshot in the extracted object for normal builds.
            Object(
                Matching,
                "sysdolphin/baselib/debug_context.s",
                add_to_all=False,
                extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
            ),
            Object(Matching, "sysdolphin/baselib/debug.c", padding="small_data+data"),
            # The source particle and generator units share a command-bank lookup.
            Object(Equivalent, "sysdolphin/baselib/particle.c"),
            Object(Equivalent, "sysdolphin/baselib/psinterpret.c", padding="small_data+data"),
            Object(Equivalent, "sysdolphin/baselib/generator.c", padding="small_data+data"),
            Object(Matching, "sysdolphin/baselib/psdisptev.c"),
            Object(Matching, "sysdolphin/baselib/psappsrt.c"),
            Object(Matching, "sysdolphin/baselib/pslist.c"),
            Object(Equivalent, "sysdolphin/baselib/axdriver.c"),
            Object(Equivalent, "sysdolphin/baselib/devcom.c"),
            Object(Matching, "sysdolphin/baselib/dvdsche.c"),
            Object(Equivalent, "sysdolphin/baselib/synth_bank.c"),
            Object(NonMatching, "sysdolphin/baselib/synth.c"),
            Object(Equivalent, "sysdolphin/baselib/synth_mix.c"),
            Object(Equivalent, "sysdolphin/baselib/synth_hako.c"),
            Object(NonMatching, "sysdolphin/baselib/synth_stream.c"),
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
            Object(Equivalent, "dolphin/thp/THPDec.c"),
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
            Object(Equivalent, "rel/ahk/ahk.cpp"),
            Object(Matching, "rel/hori/hori.cpp"),
            Object(Equivalent, "rel/shun/shun.cpp"),
            Object(Equivalent, "rel/fafa.cpp"),
            Object(Equivalent, "rel/stage01/hamburg.cpp"),
            Object(Equivalent, "rel/ana.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "rel/stage02/fighter.cpp"),
            Object(Equivalent, "rel/stage02/rouka.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "rel/stage02/car.cpp", extra_cflags=["-inline auto,deferred"]),
            Object(Equivalent, "rel/stage03/decapanel.cpp"),
            Object(Matching, "rel/stage04/jenny.cpp"),
            Object(NonMatching, "rel/trash.cpp"),
            Object(Equivalent, "rel/stage06/parent.cpp"),
            Object(Equivalent, "rel/stage07/living.cpp"),
            Object(Matching, "rel/stage08/stage08.cpp"),
            Object(Matching, "rel/stage09/ambient.cpp"),
            Object(Matching, "rel/stage11/haisui.cpp"),
            Object(Matching, "rel/stage16/ufo.cpp"),
            Object(Matching, "rel/stage17/stage17.cpp"),
            Object(Matching, "rel/stage18/kako.cpp"),
            Object(Matching, "rel/stage20/stage20.cpp"),
        ],
    },
]


if wii:
    # The linker pads with zeros and needs no map for it. Its version is the SDK compiler's, as in
    # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L335
    # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L440
    # (the dol does not tell: every linker from GC/3.0a3 to Wii/1.5 links the same file).
    config.generate_map = args.map
    config.fill_padding = False
    config.linker_version = "GC/3.0a5.2"
    wii_cflags = [
        "-nodefaults", "-proc gekko", "-align powerpc", "-enum int", "-fp hardware",
        "-O4,p", "-func_align 4", "-inline auto", "-use_lmw_stmw on", "-fp_contract on",
        "-nosyspath", "-gccinc", "-i include", "-i include/stl", f"-i build/{config.version}/include",
        "-DVERSION_R24J01",
        f"-DDTK_CONFIG_NONMATCHING={config.non_matching:d}",
    ]
    if args.warn:
        wii_cflags.append(f"-W {args.warn}")
    wii_cflags.append("-DDEBUG=1" if args.debug else "-DNDEBUG=1")
    # Game library: every game/wii unit, the REL sources built into the dol and the game files shared
    # with the GameCube. One compiler and one flag set; what retail shows for the library:
    # - -Cpp_exceptions on: 2,194 of retail's 2,250 extabindex records belong to the library's functions,
    #   in 95 of its 99 units (the other four have leaf functions only).
    # - -RTTI on: every game vtable carries its RTTI pointer (NW4R's carry none).
    # - -ipa file: with it the compiler emits a class's inline virtuals in reverse declaration order and
    #   the inline functions a caller could not expand in the order of their calls; without it both
    #   come out the other way round. Retail has the first. The vtable slots give the declaration order:
    #   CInterfaceCameraAction's inline virtuals descend through them from 0x80031EF4 to 0x80031E24 (13 of
    #   14 neighbouring slots), IScnObjCallback's three from 0x80031E20, FbEffect's Draw and Copy from
    #   0x802C19B4. CCamera::CalcAngle and CalcDistance follow InitGameOrthoCamera (0x8003607C),
    #   CLight::SetPosition and vf30 follow InitFourLightSet (0x80036254), each pair in call order.
    # - upstream's "-inline auto,deferred" on THPSimple, THPDraw, cmovie and ctoon is left out: under
    #   -ipa file it changes none of their bytes.
    # Compiler: GC/3.0a5. The decomps of the other New Play Control! titles name GC/3.0a5.2, the SDK's
    # compiler, for their game code:
    # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L363-L368
    # https://github.com/projectPiki/pik2wii/blob/c337efc6223170da79977a05f8f3d1bf8774fe73/configure.py#L291-L295
    # This library is built with GC/3.0a5 because retail has that compiler's instruction order: in
    # FindStackBase (0x80170C34) li r30, 0 stands ahead of the parameter moves, GC/3.0a5.2 puts it behind
    # them. GC/3.0a3.3 and 3.0a3.4 emit the same code as GC/3.0a5 for every unit; GC/3.0a3, 3.0a3p1 and
    # 3.0a3.2 do not.
    # -i include/rvl_msl: game/wii/csound.h holds the nw4r sound classes, whose headers need the Wii MSL.
    # -DNW4R_ASSERT: retail's game units keep the assertions of the NW4R header inlines; their Panic
    # texts are in the units' .rodata.
    wii_game_cflags = [
        *wii_cflags, "-i include/rvl_msl", "-Cpp_exceptions on", "-RTTI on", "-str reuse,readonly", "-ipa file",
        "-DNW4R_ASSERT",
    ]
    # Revolution SDK, with the Bluetooth stack: the flag set and compiler of the SDK libraries in
    # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L326-L346
    # (GC/3.0a5.2, -ipa file, -fp_contract off, -common off). -ipa file and -fp_contract off are also in
    # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/configure.py#L392-L397 and
    # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L360-L364,
    # -common off only in pik1wii. Retail agrees: no SDK unit has an extabindex record or saves registers
    # with stmw (its six stmw/lmw are in the assembly functions of OS, OSAlarm, OSContext and OSInterrupt).
    # Like ogws and wii-ipl the library has the Bluetooth stack's header directory on its include path, for WUD.
    wii_sdk_cflags = [
        *wii_cflags, "-Cpp_exceptions off", "-fp_contract off", "-common off", "-ipa file", "-use_lmw_stmw off",
        "-i include/revolution/BTE",
    ]
    # SDK files written against the dolphin-style headers take those from include/sdk (ahead of include/,
    # whose Dolphin/ directory answers to <dolphin/...> as well); the code generation flags are the library's.
    wii_sdk_gx_cflags = ["-i include/sdk", "-i include/sdk/dolphin", "-i include/sdk/msl/c", *wii_sdk_cflags]
    wii_sdk_dolphin_cflags = [
        "-i include/sdk", "-i include/sdk/dolphin", "-i include/sdk/msl/c", "-ir include/sdk/private", *wii_sdk_cflags,
    ]
    # MSL C: the flag set of the decomp the sources under src/rvl_msl come from,
    # https://github.com/xbret/xenoblade/blob/ea25691b2029394ab777bda7060139e517a13cba/configure.py#L294-L303
    # with exceptions as retail has them: 17 of the C library's 25 units have extabindex records (the
    # other eight have leaf functions only), the 31 math units have none.
    # src/rvl_msl uses the Wii MSL's own headers, upstream's MSL files upstream's.
    wii_msl_flags = ["-Cpp_exceptions on", "-str reuse,pool,readonly", "-fp_contract off", "-inline on", "-ipa file"]
    wii_msl_cflags = ["-i include/rvl_msl/msl", *wii_cflags, *wii_msl_flags]
    wii_msl_shared_cflags = ["-i include/rvl_msl", *wii_cflags, *wii_msl_flags]
    wii_msl_math_cflags = [*wii_msl_cflags, "-Cpp_exceptions off"]
    wii_msl_math_shared_cflags = [*wii_msl_shared_cflags, "-Cpp_exceptions off"]
    # Runtime: the flag set and compiler of
    # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L417-L424
    wii_runtime_cflags = [*wii_cflags, "-Cpp_exceptions off", "-RTTI off", "-str reuse,pool,readonly", "-fp_contract off"]
    config.libs = [
        {
            "lib": "game",
            "mw_version": "GC/3.0a5",
            "cflags": wii_game_cflags,
            "progress_category": "game",
            "objects": [
                # the Wii file defines Load, Unload, Print in that order (the GameCube one the reverse)
                Object(Matching, "game/cmodule.cpp", source="game/wii/cmodule.cpp"),
                # the THP player sits apart from the game's files (0x802C27B4 on). THPSimple: retail keeps the
                # small static helpers as calls, this build expands them in four functions
                Object(Equivalent, "game/THPDraw.cpp"),
                Object(Equivalent, "game/THPSimple.cpp", source="game/wii/THPSimple.cpp"),
                # one retail file on Wii (0x80092308-0x8009453C): stage_data + globalresources in forward
                # source order, sharing gStageResources/gGlobalScriptResources, @stringBase0, .data and .sdata2
                Object(Equivalent, "game/wii/stage_data.cpp"),
                # the whole file, 0x800AAD1C-0x800AC07C
                Object(NonMatching, "game/wii/homemenu.cpp"),
                Object(NonMatching, "game/wii/title.cpp"),
                Object(NonMatching, "game/wii/menu.cpp"),
                # the hud unit 0x800870E8-0x80092308, ported from the GameCube's infoscrn.cpp:
                # GetStatusFlags replaces mStatus.mFlags reads, the timer runs off gRefreshRate.
                # Its file static counters bring the weak InfoPoint dtor and the static
                # initializer at the end (retail addresses them off the unit's .bss start)
                Object(NonMatching, "game/wii/infoscrn.cpp"),
                # retail keeps OpenPath, GetResult and ReadAsync as calls, this build expands them in their callers
                Object(Equivalent, "game/wii/cfile.cpp"),
                # the Wii texture/tpl file 0x802B4DAC-0x802B56E4 (ctpl.cpp by its GC file): CTexObj's quad draws
                # and CTpl's TPL bind; its literal pool (0x805A7A50) ends with the RTTI name CTpl
                Object(NonMatching, "game/wii/ctpl.cpp"),
                # the game's nw4r sound setup 0x802B56E4-0x802B6094: loader threads, archive open/group load,
                # track fades, the 3D actor init and the static initializer; a literal pool of its own
                # (0x805A7A68) and the CSound vtable (0x80355E50)
                Object(NonMatching, "game/wii/csound.cpp"),
                # the Wii-only resource file unit 0x802B6094-0x802B6560 (cresfile.cpp by its
                # OSPanic file): ResourceFile's refcounted CFile, the CFileRequest state
                # machine and CResFile's brres accessor over the nw4r walkers. Its .rodata opens with
                # ResourceFile's RTTI name (0x802E56B0), which the class's record 0x805A1A58 points at
                Object(NonMatching, "game/wii/cresfile.cpp"),
                # the model objects 0x802B6560-0x802BA4F4 (cobj.cpp by its assert file) and the particle
                # effects 0x802BD3B4-0x802BF9F8 (ceffect.cpp): only what does not go through nw4r::g3d
                # or nw4r::ef is written, the rest waits on those libraries' headers
                Object(NonMatching, "game/wii/cobj.cpp"),
                Object(NonMatching, "game/wii/ceffect.cpp"),
                # the frame buffer effects 0x802BF9F8-0x802C19B8 (fbeffect.cpp by its string pool):
                # FbBase, FbBlur and FbEffect, the GameCube's CFbBlur and CFbOutline on a common base
                Object(NonMatching, "game/wii/fbeffect.cpp"),
                # the RFNU/RFNT font file loader + glyph cache between the console font paths; retail keeps the
                # small setup helpers as calls, this build expands them
                Object(Equivalent, "game/wii/cfont.cpp"),
                # init.cpp (the name is in its OSPanic call)
                Object(NonMatching, "game/wii/init.cpp"),
                # the whole file. Retail keeps the small pad functions (Collect*, Init) as calls where this build
                # expands them; IsGameCubePadActive is inline-declared and expanded in Update (retail 0x802B2528),
                # with its standalone copy at 0x802B1D84
                Object(Equivalent, "game/wii/cpad.cpp"),
                # cgs.cpp from the camera on, 0x802A80FC-0x802AEA44; it includes cgs_scrn.cpp and
                # cgs_chan.cpp, whose asserts share its string pool. Retail calls DrawGsTriangleVertices from
                # DrawGsVertexQuad and MeasureStrokeTextWidth from DrawGsStrokeText, this build expands both
                Object(NonMatching, "game/wii/cgs.cpp"),
                # NW4R scene adapter after cgs.cpp's static initialiser, named by its pointer assert
                Object(NonMatching, "game/wii/cgs_nw.cpp"),
                # the message system between evt.cpp's destructors and cpadact.cpp; the
                # GameCube file's VERSION_JP branches are the reconstruction base
                Object(NonMatching, "game/wii/msg.cpp"),
                # the Wii's shared helper unit 0x802A5358-0x802A7478: Shift-JIS, HSD matrix
                # and collision helpers from the GameCube's ut.cpp + mtx.c; the CVec
                # operators and PSVEC calls stay calls in retail
                Object(NonMatching, "game/wii/ut.cpp"),
                # the Wii memory manager 0x802A7478-0x802A7FB4 (mem.cpp by its OSPanic file):
                # the GameCube table allocator over a MEM2 arena plus InitMem1/InitMem2's two
                # expanded heaps; the small helpers GetAllocSize/GetFreeSize stay calls in retail
                Object(NonMatching, "game/wii/mem.cpp"),
                # the map floor collision behind cobj.cpp, 0x802BA4F4-0x802BD294
                Object(NonMatching, "game/wii/ctrigon.cpp"),
                # CObjVec::Step between mem.cpp and cgs.cpp, file name unknown
                Object(Matching, "game/wii/cobjvec.cpp"),
                Object(Equivalent, "game/wii/cpadact.cpp"),
                # the out-of-line CCamera::SetAngle(const Vec&) copy plus a CThread global
                # that nothing references
                Object(Matching, "game/wii/ccamera.cpp"),
                # retail tests the NAND result codes with range checks and calls CancelNandGameFile; this
                # build emits compare chains and expands it
                Object(Equivalent, "game/wii/nandfile.cpp"),
                # retail has no call to StartWiiSaveJob (declared inline, inlined into its
                # callers) while BuildWiiSaveBanner and CheckWiiSaveBanner are reached via bl
                Object(NonMatching, "game/wii/savemanager.cpp"),
                # the class vtables sit in a separate split, so the source-built object cannot be linked beside it
                Object(NonMatching, "game/cinterpolationeaseout.cpp", source="game/wii/cinterpolationeaseout.cpp"),
                # the Wii file queries the player position through the vtable GetPosition and calls
                # FindEnabledCameraAreaContainingPoint instead of open-coding the record loop; the
                # DrawGs debug draws and the corner-Vec extern stay GameCube-only. The global's __sinit
                # stores the vtable and __construct_arrays mGroups[256] at _2034 (retail 0x801542A0);
                # CCameraActionAreaEx's layout is shared with the GameCube
                Object(NonMatching, "game/ccameraactionareaex.cpp", source="game/wii/ccameraactionareaex.cpp"),
                # chibi robo's actions, the GameCube's objb_act.cpp, retail 0x800F48E0-0x8010E548: the lift, hang,
                # jump, ladder, rope and push actions, the tumble action, then the copter, popper and radar actions;
                # the functions come in the reverse of the GameCube's order, GetTargetFloorPosition first
                Object(NonMatching, "game/wii/objb_act.cpp"),
                # the attachment objects (copter, popper, radar, OX mark), retail
                # 0x8010E548-0x8010F944: the action code calls their anim helpers with plain
                # bl, so they were a separate file (inside objb_act.cpp the compiler would expand them)
                Object(NonMatching, "game/wii/xobjattachment.cpp"),
                # the whole cord in one unit on the Wii (retail 0x80110C2C-0x80111ADC): nodes, the
                # draw entry that takes the node block, InitPlugCord's function-scope static point
                # array and ResetPlugCordPoints share one literal pool
                Object(NonMatching, "game/wii/xobjplug.cpp"),
                Object(NonMatching, "game/wii/xobjplugcord.cpp"),
                # the area and map camera halves are two retail files, each with its own __FILE__ string pool
                Object(NonMatching, "game/wii/ccameraactionarea.cpp"),
                Object(NonMatching, "game/wii/ccameraactionmap2.cpp"),
                # the object file, retail 0x800AC07C-0x800BD6B4 (xobj.cpp, the name its string pool holds): XObj's
                # init/reset, placement load, release, update, draw dispatch, material helpers and animation pair, the
                # collision floors, screen projections and event virtuals, the animation event table, gCustomShadow and
                # the static initializer that registers its destructor
                Object(NonMatching, "game/wii/xobj.cpp"),
                # retail xobj_ut.cpp, 0x800BD6B4-0x800C659C: object pools, member and pool-subclass
                # ctors/dtors, stage spawn, reader threads, and XAction base
                Object(NonMatching, "game/wii/xobj_ut.cpp"),
                # the event script runner, 0x8009453C-0x800A1938 (with the destructors its static
                # initializer registers)
                Object(NonMatching, "game/wii/evt.cpp"),
                # the aim records' init and tracker and the CustomShadow pair, 0x800C659C-0x800C733C: a literal
                # pool of its own from 0x805A4E40 and the strings CustomShadow and head_chn ahead of the scene
                # camera's (0x802DA320-0x802DA340)
                Object(NonMatching, "game/wii/customshadow.cpp"),
                # the scene camera file, 0x800C733C-0x800C7C54 (xobj_camera.cpp, the name its assert holds): the
                # CCamera virtuals defined here and XObjScnCam's overrides
                Object(NonMatching, "game/wii/xobj_camera.cpp"),
                # the light object, 0x800C7C54-0x800C7CC4: XObjScnCam's this-adjusting thunk closes the camera file
                # ahead of it, XObjLight's own thunk closes it; its RTTI name (0x802DA398), record (0x805A1088) and
                # vtable (0x80303A40) follow the camera's
                Object(NonMatching, "game/wii/xobj_light.cpp"),
                # the map object, 0x800C7CC4-0x800C9E84 (xobj_map.cpp, the name its assert holds): XObjMap's
                # overrides from InitializeObject on, which follows XObjLight's thunk, the record lists and the
                # scene-proc draw callback
                Object(NonMatching, "game/wii/xobj_map.cpp"),
                # the player object's file, 0x800C9E84-0x800F48E0: the player, the ring menus, the
                # suit-change trail and the HUD point particles
                Object(NonMatching, "game/wii/xobj_chr.cpp"),
                # the helpers the GameCube file inlines stay calls in retail
                Object(NonMatching, "game/wii/cprimitive.cpp"),
                # retail's Update calls Stop, this build expands it
                Object(Equivalent, "game/cmovie.cpp", source="game/wii/cmovie.cpp"),
                # member offsets are shared with the GameCube class (mEyeInterps _18C, mFovInterps
                # _330, the interp pointers _44-_54); the Wii vtable re-orders the Vec& overloads
                Object(NonMatching, "game/ccameraactionevt.cpp", source="game/wii/ccameraactionevt.cpp"),
                # Wii layout: no mYaw, drag pan over gWiiPointer, four edge quads and a
                # CScrnWipeTile at _284 whose vptr sits behind CScrnColor's data at _2B4
                Object(NonMatching, "game/wii/ccameraactionscroll2.cpp"),
                # shared class layout with the GameCube; the Wii file goes through the player
                # vtable (GetMtxPtr _AC, GetCameraTarget _1B0) and reads the remote's direction
                # bits from gWiiPointer instead of an HSD pad
                Object(NonMatching, "game/wii/ccameraactionchase.cpp"),
                # the Wii class is larger (pointer tracker and two response curves); the
                # remote's pointer aims the look while the GameCube file is stick-only
                Object(NonMatching, "game/wii/ccameraactioneye.cpp"),
                # SetObj keeps its signature but the Wii body always clears the binding; the camera's
                # vectors sit in CCamera::mView here
                Object(Matching, "game/wii/ccameraactionanim.cpp"),
                # member offsets shared with the GameCube class (mTarget _40, mInterestMode _58);
                # the Wii file runs the functions in the binary's own order and goes through the
                # Wii player vtable and CCamera::mView where the GameCube used XObj and mCamera
                Object(NonMatching, "game/wii/ccameraactionreset.cpp"),
                # member offsets shared with the GameCube classes; the Wii file consumes the
                # remote's dpad bits on gWiiPointer.mFlags and the player Y rotation comes
                # through a vtable call instead of HSD_JObjGetRotationY
                Object(Matching, "game/wii/ccameraactionscroll.cpp"),
                # the Wii camera is the base subobject, so the GameCube control fields sit 0x64
                # higher; the remote's flag words replace the HSD pad reads and the Wii vtable
                # keeps only CCamera's functions, so the class adds no virtuals of its own
                Object(NonMatching, "game/wii/cmotioncontrolcamera.cpp"),
                # one retail file, the GameCube's params.cpp and inventory.cpp: the Wii Params and
                # Inventory layouts match the GameCube classes (mRank _08, mMoney _14, mScrap _18,
                # mInventory _3C); the HUD callbacks it calls are empty stubs. The Wii file carries
                # the functions in the Wii's order: the GameCube order is the exact reverse, so a
                # shared source cannot link here. RemoveInventoryItemCount re-reads mCount for
                # `count` instead of subtracting in one expression
                Object(NonMatching, "game/wii/params.cpp"),
                # the sound object, a file of its own as on the GameCube (objb_sound.cpp)
                Object(NonMatching, "game/wii/objb_sound.cpp"),
                # one retail file, 0x801143A0-0x80119220: the item, coin, hbox, dust and free
                # objects. The Wii XObjHBox's carried part is an embedded plain XObj (_9B0) behind
                # the 155-slot chain vtable; the dust pile's event wait (UpdateDustEvent) and the
                # shared billboard body (fn_80118058) are free-standing, SetAnim a passthrough to
                # XObj::SetAnim; the coin's two sound fades (vtable _20C/_210) follow the free
                # object's code, and the __sinit registers the three per-kind collection flags
                Object(NonMatching, "game/wii/xobjfree.cpp"),
                # the rising lifts and their camera action. GameCube layout
                # shifted 0x28 behind the bigger XObj; the camera's Update, HandleEventCommand
                # and a few small helpers have no source
                Object(NonMatching, "game/wii/objb_leticker.cpp"),
                Object(NonMatching, "game/wii/objb_army.cpp"),
                # the spiders, one retail file each (0x8012063C, 0x80128C84 and 0x80132330 on): the Wii keeps the
                # GameCube files' functions in reverse order, ~XObjSpider and the ctors sit in the pool ctor block,
                # and the small spider's status table functions follow its __sinit inside its file
                Object(NonMatching, "game/wii/xobjspider.cpp"),
                Object(NonMatching, "game/wii/xobjspidersmall.cpp"),
                Object(NonMatching, "game/wii/xobjspiderboss.cpp"),
                Object(NonMatching, "game/wii/xobjactor.cpp"),
                Object(NonMatching, "game/wii/xobjactor3.cpp"),
                Object(NonMatching, "game/wii/xobjactortoy.cpp"),
                Object(NonMatching, "rel/stage02/fighter.cpp", source="rel/wii/stage02/fighter.cpp"),
                Object(NonMatching, "rel/stage02/car.cpp", source="rel/wii/stage02/car.cpp"),
                Object(NonMatching, "rel/stage02/rouka.cpp", source="rel/wii/stage02/rouka.cpp"),
                Object(NonMatching, "rel/stage03/decapanel.cpp", source="rel/wii/stage03/decapanel.cpp"),
                Object(NonMatching, "rel/stage20/stage20.cpp", source="rel/wii/stage20/stage20.cpp"),
                Object(Matching, "rel/wii/r33.cpp"),
                Object(NonMatching, "rel/stage16/ufo.cpp", source="rel/wii/stage16/ufo.cpp"),
                Object(NonMatching, "rel/stage17/stage17.cpp", source="rel/wii/stage17/stage17.cpp"),
                Object(NonMatching, "rel/stage11/haisui.cpp", source="rel/wii/stage11/haisui.cpp"),
                Object(NonMatching, "rel/stage18/kako.cpp", source="rel/wii/stage18/kako.cpp"),
                Object(NonMatching, "rel/stage08/stage08.cpp", source="rel/wii/stage08/stage08.cpp"),
                Object(NonMatching, "rel/stage09/ambient.cpp", source="rel/wii/stage09/ambient.cpp"),
                Object(NonMatching, "rel/stage04/jenny.cpp", source="rel/wii/stage04/jenny.cpp"),
                Object(NonMatching, "rel/stage06/parent.cpp", source="rel/wii/stage06/parent.cpp"),
                Object(NonMatching, "rel/stage07/living.cpp", source="rel/wii/stage07/living.cpp"),
                Object(NonMatching, "rel/fafa.cpp", source="rel/wii/fafa.cpp"),
                Object(NonMatching, "rel/ana.cpp", source="rel/wii/ana.cpp"),
                Object(NonMatching, "rel/trash.cpp", source="rel/wii/trash.cpp"),
                Object(NonMatching, "rel/stage01/hamburg.cpp", source="rel/wii/stage01/hamburg.cpp"),
                Object(NonMatching, "rel/stage01/hamburgcmd.cpp", source="rel/wii/stage01/hamburgcmd.cpp"),
                Object(NonMatching, "game/wii/xobjactorjenny.cpp"),
                Object(NonMatching, "game/wii/xobjactormama.cpp"),
                Object(NonMatching, "game/wii/xobjactorpapa.cpp"),
                Object(NonMatching, "game/wii/xobjactortao.cpp"),
                Object(NonMatching, "game/wii/xobjactordeca.cpp"),
                # the desc struct is kept under the HSD_ImageDesc name (retail stores at +0x800
                # match its field layout); no sysdolphin on Wii
                Object(Equivalent, "game/ctoon.cpp"),
                # the game's main file, retail 0x80017BC0-0x800354DC (game.cpp, the name its string pool holds): main
                # and CBase, the game's operator new and delete, the frame-buffer textures, CGame's start, update, draw
                # and destructor, the camera action and interpolation methods, gGame and the static initializer
                Object(NonMatching, "game/wii/game.cpp"),
                # the screen file, 0x8003CEB0-0x80042C54: shakes, fades, the wipes and the robo eyes. Its literal
                # pool (0x805A2C78) and its run of RTTI names (CScrnRoboeyes .. _GXTexObj, 0x802C63A0) end where
                # the dust particles' pool starts again with 0.0f, 1.0f and the int-to-float bias (0x805A2D38)
                Object(NonMatching, "game/wii/scrn.cpp"),
                # the dust particles, 0x80042C54-0x8004330C: their own literal pool from 0x805A2D38 and the RTTI
                # names CPtclDust3, CPtclDust2 and CPtclOne (0x802C6420-0x802C6448)
                Object(NonMatching, "game/wii/ptcldust.cpp"),
                # Cursor and the object classes' small virtuals, 0x8004330C-0x80044508: the literal pool from
                # 0x805A2D60 ends with the short RTTI names Cursor, XObj2D, XObj and CObj
                Object(NonMatching, "game/wii/cursor.cpp"),
                # the boot logos, 0x80044508-0x80044FD8: CFileLogo and the Logo functions, with the literal pool
                # from 0x805A2DA0 and the RTTI name CFileLogo (0x802C6448)
                Object(NonMatching, "game/wii/logo.cpp"),
                # retail has extab entries for the three functions and holds them _prolog first. Nothing calls
                # _epilog and _unresolved: retail kept them through its linker script (the REL entry points),
                # the linker here strips them, so the unit stays unlinked
                Object(Equivalent, "rel/module.c", source="rel/wii/module.cpp"),
                # the Wii sound file 0x80036694-0x8003CEB0: the sound front end,
                # the sound banks, the sound picks, the glyph sounds, the stage reverb and AnimSfx. The
                # nw4r sound headers need the Wii MSL's <cstdarg> and <new>
                Object(NonMatching, "game/wii/sound.cpp"),
            ],
        },
        {
            # Broadcom's Bluetooth stack (BTE) after wii-ipl's reconstruction. Two compilers, as wii-ipl has
            # them: the Wii port layer is built with the SDK's GC/3.0a5.2, the stack itself (bd.c onwards)
            # with GC/3.0a5,
            # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L1578-L1659
            "lib": "BTE",
            "mw_version": "GC/3.0a5.2",
            "cflags": wii_sdk_cflags,
            "progress_category": "sdk",
            "objects": [
                *[
                    Object(Matching, f"revolution/BTE/{name}.c")
                    for name in [
                        "gki_buffer", "gki_time", "gki_ppc", "hcisu_h2", "uusb_ppc", "bta_dm_cfg", "bta_hh_cfg",
                        "bta_sys_cfg", "bte_hcisu", "bte_init", "bte_logmsg", "bte_main", "btu_task1",
                    ]
                ],
            ],
        },
        {
            "lib": "BTE (stack)",
            "mw_version": "GC/3.0a5",
            "cflags": wii_sdk_cflags,
            "progress_category": "sdk",
            "objects": [
                *[
                    Object(Matching, f"revolution/BTE/{name}.c")
                    for name in [
                        "bd", "bta_sys_conn", "bta_sys_main", "ptim", "utl", "bta_dm_act", "bta_dm_api",
                        "bta_dm_main", "bta_dm_pm", "bta_hh_act", "bta_hh_api", "bta_hh_main", "bta_hh_utils",
                        "btm_acl", "btm_dev", "btm_devctl", "btm_discovery", "btm_inq", "btm_main", "btm_pm",
                        "btm_sco", "btm_sec", "btu_hcif", "btu_init", "wbt_ext", "gap_api", "gap_conn", "gap_utils",
                        "hcicmds", "hidd_api", "hidd_conn", "hidd_mgmt", "hidd_pm", "hidh_api", "hidh_conn",
                        "l2c_api", "l2c_csm", "l2c_link", "l2c_main", "l2c_utils", "port_api", "port_rfc",
                        "port_utils", "rfc_l2cap_if", "rfc_mx_fsm", "rfc_port_fsm", "rfc_port_if", "rfc_ts_frames",
                        "rfc_utils", "sdp_api", "sdp_db", "sdp_discovery", "sdp_main", "sdp_server", "sdp_utils",
                    ]
                ],
            ],
        },
        {
            # NintendoWare for Revolution (nw4r::ut, db, math, ef, g3d, snd), retail 0x80234080-0x802A5358.
            # Compiler: the libraries' version strings carry CodeWarrior build 0x4199_60831, GC/3.0a5.2.
            # Flags: -ipa file and -fp_contract off as the NW4R libraries of
            # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L309-L314
            # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L373-L378
            # Retail has no stmw/lmw anywhere in the block and no RTTI records beside its vtables.
            "lib": "nw4r",
            "mw_version": "GC/3.0a5.2",
            "cflags": [
                "-i include/rvl_msl", *wii_cflags, "-Cpp_exceptions off", "-RTTI off", "-fp_contract off", "-ipa file",
                "-use_lmw_stmw off", "-enc SJIS",
            ],
            "progress_category": "nw4r",
            "objects": [
                Object(Matching, "nw4r/ut/ut_list.cpp"),
                Object(Matching, "nw4r/ut/ut_LinkList.cpp"),
                Object(Matching, "nw4r/ut/ut_binaryFileFormat.cpp"),
                Object(Matching, "nw4r/ut/ut_CharStrmReader.cpp"),
                Object(Matching, "nw4r/ut/ut_IOStream.cpp"),
                Object(Matching, "nw4r/ut/ut_FileStream.cpp"),
                Object(Matching, "nw4r/ut/ut_DvdFileStream.cpp"),
                Object(Matching, "nw4r/ut/ut_DvdLockedFileStream.cpp"),
                Object(Matching, "nw4r/ut/ut_LockedCache.cpp"),
                Object(Matching, "nw4r/ut/ut_Font.cpp"),
                Object(Matching, "nw4r/ut/ut_RomFont.cpp"),
                Object(Matching, "nw4r/ut/ut_ResFontBase.cpp"),
                Object(Matching, "nw4r/ut/ut_ResFont.cpp"),
                # nw4r::db (0x80235D54-0x802362B8)
                Object(Matching, "nw4r/db/db_console.cpp"),
                Object(NonMatching, "nw4r/db/db_assert.cpp"),
                Object(NonMatching, "nw4r/math/math_arithmetic.cpp"),
                Object(NonMatching, "nw4r/math/math_triangular.cpp"),
                Object(NonMatching, "nw4r/math/math_types.cpp"),
                # retail's .sdata2 starts with 0.5f and 0.0f, here they come after the two
                # TanDeg constants: a function ahead of FRUSTUM::Set that the linker removed used them
                # (the reference decomps force the order with a macro)
                Object(Equivalent, "nw4r/math/math_geometry.cpp"),
                # nw4r::ef (0x802362B8-0x8025B5A4), version text of 23.1.2009; after wiiplay's older ef (8.6.2007)
                # util and smooth stripe differ from retail in their literal pools only (util and postfield
                # in another order, smooth stripe .sdata2/.sbss); animcurve, postfield and particlemanager
                # have open functions (see // NONMATCHING in the files); emitter's CreateEmitterTmp and
                # RestructMatrix compute what retail does (scalar VEC3 inlines, retail's are paired singles).
                Object(Matching, "nw4r/ef/ef_draworder.cpp"),
                Object(Matching, "nw4r/ef/ef_effect.cpp"),
                Object(Matching, "nw4r/ef/ef_effectsystem.cpp"),
                Object(Equivalent, "nw4r/ef/ef_emitter.cpp"),
                Object(NonMatching, "nw4r/ef/ef_animcurve.cpp"),
                Object(NonMatching, "nw4r/ef/ef_postfield.cpp"),
                Object(NonMatching, "nw4r/ef/ef_particle.cpp"),
                Object(NonMatching, "nw4r/ef/ef_particlemanager.cpp"),
                Object(Matching, "nw4r/ef/ef_resource.cpp"),
                Object(Equivalent, "nw4r/ef/ef_util.cpp"),
                Object(Matching, "nw4r/ef/ef_handle.cpp"),
                Object(NonMatching, "nw4r/ef/ef_emitterform.cpp"),
                Object(Matching, "nw4r/ef/ef_creationqueue.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_emform.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_point.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_line.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_disc.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_sphere.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_cylinder.cpp"),
                Object(Matching, "nw4r/ef/emform/ef_torus.cpp"),
                Object(NonMatching, "nw4r/ef/emform/ef_cube.cpp"),
                Object(Matching, "nw4r/ef/drawstrategy/ef_drawstrategybuilder.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawstrategyimpl.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawbillboardstrategy.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawdirectionalstrategy.cpp"),
                Object(Matching, "nw4r/ef/drawstrategy/ef_drawfreestrategy.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawlinestrategy.cpp"),
                Object(Matching, "nw4r/ef/drawstrategy/ef_drawpointstrategy.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawstripestrategy.cpp"),
                Object(NonMatching, "nw4r/ef/drawstrategy/ef_drawsmoothstripestrategy.cpp"),
                Object(Matching, "nw4r/ef/ef_res_emitter_ac.cpp"),
                # nw4r::g3d (0x8025B5A4-0x80282CA0)
                Object(Matching, "nw4r/g3d/res/g3d_rescommon.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resdict.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resfile.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resmdl.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resshp.cpp"),
                # SetNumTevStages expands GXSetTevOrder, which retail calls (see the comment in the source).
                Object(NonMatching, "nw4r/g3d/res/g3d_restev.cpp"),
                # retail's .sdata2 starts with 0.0f and 1.0f, ahead of GetLyrRate's own 0.6 and conversion
                # constant; here 0.6 comes first and 1.0f after the conversion constant
                Object(Equivalent, "nw4r/g3d/res/g3d_resmat.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resvtx.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_restex.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resnode.cpp"),
                Object(NonMatching, "nw4r/g3d/res/g3d_resanm.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmvis.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmclr.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmtexpat.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmtexsrt.cpp"),
                # its first line turns fp_contract on, as in
                # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/src/nw4r/g3d/res/g3d_resanmchr.cpp#L1
                # https://github.com/xbret/xenoblade/blob/ea25691b2029394ab777bda7060139e517a13cba/libs/nw4r/src/g3d/res/g3d_resanmchr.cpp#L1
                Object(NonMatching, "nw4r/g3d/res/g3d_resanmchr.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_reslightset.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmamblight.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmlight.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmfog.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmcamera.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmscn.cpp"),
                Object(Matching, "nw4r/g3d/res/g3d_resanmshp.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_transform.cpp"),
                Object(Matching, "nw4r/g3d/g3d_anmvis.cpp"),
                Object(Matching, "nw4r/g3d/g3d_anmclr.cpp"),
                Object(Matching, "nw4r/g3d/g3d_anmtexpat.cpp"),
                Object(Matching, "nw4r/g3d/g3d_anmtexsrt.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_anmchr.cpp"),
                Object(Matching, "nw4r/g3d/g3d_anmshp.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_anmscn.cpp"),
                # not linked: retail emits G3dObj's weak virtuals as IsDerivedFrom, GetTypeName, GetTypeObj
                # (0x8026C5EC), this source as GetTypeName, GetTypeObj, IsDerivedFrom. xenoblade gets retail's
                # order with a DECOMP_FORCEACTIVE reference to IsDerivedFrom at the end of the file, wiiplay and ogws
                # too. The compiler emits a class's weak virtuals in reverse order of declaration; defining
                # IsDerivedFrom inline behind the class instead of inside it changes nothing.
                Object(NonMatching, "nw4r/g3d/g3d_obj.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_anmobj.cpp"),
                Object(Matching, "nw4r/g3d/platform/g3d_gpu.cpp"),
                Object(NonMatching, "nw4r/g3d/platform/g3d_cpu.cpp"),
                Object(Matching, "nw4r/g3d/g3d_state.cpp"),
                Object(Matching, "nw4r/g3d/g3d_draw1mat1shp.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_calcview.cpp"),
                Object(Matching, "nw4r/g3d/g3d_dcc.cpp"),
                Object(Matching, "nw4r/g3d/g3d_workmem.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_calcworld.cpp"),
                Object(Matching, "nw4r/g3d/g3d_draw.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_camera.cpp"),
                Object(Matching, "nw4r/g3d/dcc/g3d_basic.cpp"),
                Object(Matching, "nw4r/g3d/dcc/g3d_maya.cpp"),
                Object(Matching, "nw4r/g3d/dcc/g3d_xsi.cpp"),
                Object(Matching, "nw4r/g3d/dcc/g3d_3dsmax.cpp"),
                Object(Matching, "nw4r/g3d/g3d_scnobj.cpp"),
                Object(Matching, "nw4r/g3d/g3d_scnroot.cpp"),
                Object(Matching, "nw4r/g3d/g3d_scnmdlsmpl.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_scnmdl.cpp"),
                Object(Matching, "nw4r/g3d/g3d_calcmaterial.cpp"),
                Object(Matching, "nw4r/g3d/g3d_init.cpp"),
                Object(Matching, "nw4r/g3d/g3d_scnproc.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_fog.cpp"),
                Object(Matching, "nw4r/g3d/g3d_light.cpp"),
                Object(NonMatching, "nw4r/g3d/g3d_calcvtx.cpp"),
                # nw4r::snd (0x80283EA8-0x802A5358)
                Object(Matching, "nw4r/snd/snd_AxManager.cpp"),
                Object(Matching, "nw4r/snd/snd_AxVoice.cpp"),
                Object(Matching, "nw4r/snd/snd_AxVoiceManager.cpp"),
                Object(Matching, "nw4r/snd/snd_AxfxImpl.cpp"),
                Object(Matching, "nw4r/snd/snd_Bank.cpp"),
                Object(NonMatching, "nw4r/snd/snd_BankFile.cpp"),
                Object(Matching, "nw4r/snd/snd_BasicPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_BasicSound.cpp"),
                Object(Matching, "nw4r/snd/snd_BiquadFilterPreset.cpp"),
                Object(Matching, "nw4r/snd/snd_Channel.cpp"),
                Object(Matching, "nw4r/snd/snd_DisposeCallbackManager.cpp"),
                Object(Matching, "nw4r/snd/snd_DvdSoundArchive.cpp"),
                Object(Matching, "nw4r/snd/snd_EnvGenerator.cpp"),
                Object(Matching, "nw4r/snd/snd_ExternalSoundPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_FrameHeap.cpp"),
                Object(Matching, "nw4r/snd/snd_FxReverbHiDpl2.cpp"),
                Object(Matching, "nw4r/snd/snd_InstancePool.cpp"),
                Object(Matching, "nw4r/snd/snd_Lfo.cpp"),
                Object(Matching, "nw4r/snd/snd_MidiSeqPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_MmlParser.cpp"),
                Object(Matching, "nw4r/snd/snd_MmlSeqTrack.cpp"),
                Object(Matching, "nw4r/snd/snd_MmlSeqTrackAllocator.cpp"),
                Object(Matching, "nw4r/snd/snd_PlayerHeap.cpp"),
                Object(Matching, "nw4r/snd/snd_RemoteSpeaker.cpp"),
                Object(Matching, "nw4r/snd/snd_RemoteSpeakerManager.cpp"),
                Object(Matching, "nw4r/snd/snd_SeqFile.cpp"),
                Object(Matching, "nw4r/snd/snd_SeqPlayer.cpp"),
                # the constructor stores mPreparedFlag after mStartOffset (see the NONMATCHING note)
                Object(NonMatching, "nw4r/snd/snd_SeqSound.cpp"),
                Object(Matching, "nw4r/snd/snd_SeqSoundHandle.cpp"),
                Object(Matching, "nw4r/snd/snd_SeqTrack.cpp"),
                Object(NonMatching, "nw4r/snd/snd_Sound3DActor.cpp"),
                Object(NonMatching, "nw4r/snd/snd_Sound3DCalculator.cpp"),
                Object(Matching, "nw4r/snd/snd_Sound3DEngine.cpp"),
                Object(NonMatching, "nw4r/snd/snd_Sound3DListener.cpp"),
                Object(Matching, "nw4r/snd/snd_Sound3DManager.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundActor.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundArchive.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundArchiveFile.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundArchiveLoader.cpp"),
                # the linker strips SortPriorityList's three unreferenced TMP_NUM constants, which the
                # report counts against the unit's .sdata2
                Object(Matching, "nw4r/snd/snd_SoundArchivePlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundHandle.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundHeap.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundStartable.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundSystem.cpp"),
                Object(Matching, "nw4r/snd/snd_SoundThread.cpp"),
                Object(Matching, "nw4r/snd/snd_StrmChannel.cpp"),
                Object(Matching, "nw4r/snd/snd_StrmFile.cpp"),
                # all 45 functions match; retail's .sdata2 orders 0.0f and the int-to-float biases first
                # (likely from a dead-stripped function)
                Object(Equivalent, "nw4r/snd/snd_StrmPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_StrmSound.cpp"),
                Object(Matching, "nw4r/snd/snd_StrmSoundHandle.cpp"),
                Object(Matching, "nw4r/snd/snd_Task.cpp"),
                Object(Matching, "nw4r/snd/snd_TaskManager.cpp"),
                Object(Matching, "nw4r/snd/snd_TaskThread.cpp"),
                Object(Matching, "nw4r/snd/snd_Voice.cpp"),
                Object(Matching, "nw4r/snd/snd_VoiceManager.cpp"),
                Object(Matching, "nw4r/snd/snd_Util.cpp"),
                Object(Matching, "nw4r/snd/snd_WaveArchive.cpp"),
                Object(Matching, "nw4r/snd/snd_WaveFile.cpp"),
                Object(Matching, "nw4r/snd/snd_WaveSound.cpp"),
                Object(Matching, "nw4r/snd/snd_WaveSoundHandle.cpp"),
                Object(Matching, "nw4r/snd/snd_WsdFile.cpp"),
                Object(Matching, "nw4r/snd/snd_WsdPlayer.cpp"),
                Object(Matching, "nw4r/snd/snd_adpcm.cpp"),
            ],
        },
        {
            # homebuttonLib, the HOME Button Menu (retail 0x80203864-0x80222DEC, RVL_SDK HBM of Sep 24 2008):
            # homebutton::, its own copies of NW4R (nw4hbm::lyt, math, ut) and of MIX/SYN/SEQ.
            # Compiler: the library's version string carries build 0x4199_60831, which is GC/3.0a5.2.
            # Flags: the SDK's with -RTTI on -sdata 0 -sdata2 0, as
            # https://github.com/projectPiki/pik2wii/blob/c337efc6223170da79977a05f8f3d1bf8774fe73/configure.py#L341-L343
            # Retail agrees: RTTI records beside the vtables in .data, no small data read anywhere in the
            # block (floats come from .rodata), no stmw/lmw.
            "lib": "homebuttonLib",
            "mw_version": "GC/3.0a5.2",
            "cflags": [
                "-i include/homebuttonLib", "-i include/rvl_msl/msl", *wii_cflags, "-Cpp_exceptions off", "-RTTI on",
                "-fp_contract off", "-ipa file", "-use_lmw_stmw off", "-sdata 0", "-sdata2 0", "-enc SJIS",
            ],
            "progress_category": "sdk",
            "objects": [
                Object(Matching, "homebuttonLib/HBMFrameController.cpp"),
                Object(Matching, "homebuttonLib/HBMAnmController.cpp"),
                Object(Matching, "homebuttonLib/HBMGUIManager.cpp"),
                Object(Matching, "homebuttonLib/HBMController.cpp"),
                Object(Matching, "homebuttonLib/HBMRemoteSpk.cpp"),
                Object(Matching, "homebuttonLib/HBMAxSound.cpp"),
                Object(Matching, "homebuttonLib/HBMCommon.cpp"),
                Object(Matching, "homebuttonLib/HBMBase.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_animation.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_arcResourceAccessor.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_bounding.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_common.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_drawInfo.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_group.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_layout.cpp"),
                Object(NonMatching, "homebuttonLib/nw4hbm/lyt/lyt_material.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_pane.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_picture.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_resourceAccessor.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/lyt/lyt_textBox.cpp"),
                Object(NonMatching, "homebuttonLib/nw4hbm/lyt/lyt_window.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/math/math_triangular.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_binaryFileFormat.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_CharStrmReader.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_CharWriter.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_Font.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_LinkList.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_list.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_ResFont.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_ResFontBase.cpp"),
                Object(NonMatching, "homebuttonLib/nw4hbm/ut/ut_TagProcessorBase.cpp"),
                Object(Matching, "homebuttonLib/nw4hbm/ut/ut_TextWriterBase.cpp"),
                Object(Matching, "homebuttonLib/sound/mix.cpp"),
                Object(Matching, "homebuttonLib/sound/syn.cpp"),
                Object(Matching, "homebuttonLib/sound/synctrl.cpp"),
                Object(Matching, "homebuttonLib/sound/synenv.cpp"),
                Object(Matching, "homebuttonLib/sound/synmix.cpp"),
                Object(Matching, "homebuttonLib/sound/synpitch.cpp"),
                Object(Matching, "homebuttonLib/sound/synsample.cpp"),
                Object(Matching, "homebuttonLib/sound/synvoice.cpp"),
                Object(Matching, "homebuttonLib/sound/seq.cpp"),
            ],
        },
        {
            "lib": "RevolutionSDK",
            "mw_version": "GC/3.0a5.2",
            "cflags": wii_sdk_cflags,
            "progress_category": "sdk",
            "objects": [
                Object(Matching, "revolution/OS/OSStateFlags.c"),
                Object(Matching, "revolution/AX/AX.c"),
                Object(Matching, "revolution/OS/OSArena.c"),
                Object(Matching, "revolution/OS/OSAudioSystem.c"),
                Object(Equivalent, "revolution/OS/OSAlarm.c", cflags=wii_sdk_dolphin_cflags),
                Object(
                    Equivalent,
                    "revolution/OS/os_exception_vectors.s",
                    add_to_all=False,
                    extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
                ),
                Object(Matching, "revolution/OS/OSAlloc.c"),
                Object(Equivalent, "revolution/OS/OSCache.c"),
                Object(Equivalent, "revolution/OS/os_cache_lines.s", add_to_all=False),
                Object(Equivalent, "revolution/OS/os_locked_cache.s", add_to_all=False),
                Object(Equivalent, "revolution/OS/OSContext.c"),
                Object(
                    Equivalent,
                    "revolution/OS/os_context_switch.s",
                    add_to_all=False,
                    extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
                ),
                Object(
                    Equivalent,
                    "revolution/OS/os_fpu_context.s",
                    add_to_all=False,
                    extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
                ),
                Object(Matching, "revolution/OS/OSError.c"),
                Object(Equivalent, "revolution/OS/OSInterrupt.c"),
                Object(Equivalent, "revolution/OS/os_interrupt_mask.s", add_to_all=False),
                Object(
                    Equivalent,
                    "revolution/OS/os_interrupt_entry.s",
                    add_to_all=False,
                    extra_as_implicit=["include/sdk/private/os/exception_context.inc"],
                ),
                Object(Matching, "revolution/OS/OSFatal.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/OS/OSFont.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "dolphin/os/OSMessage.c"),
                Object(Matching, "revolution/OS/OSMutex.c"),
                Object(Matching, "revolution/OS/OSRtc.c", cflags=wii_sdk_dolphin_cflags),
                # upstream's GameCube file; it includes <dolphin/*.h>, which resolves under include/sdk
                Object(Matching, "dolphin/os/OSStopwatch.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/OS/os_syscall_vector.s", add_to_all=False),
                Object(Matching, "revolution/OS/OSSync.c"),
                Object(NonMatching, "revolution/OS/OSThread.c"),
                Object(Matching, "revolution/OS/OSLink.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/OS/os_timebase.s", add_to_all=False),
                Object(Matching, "revolution/OS/OSTime.c", cflags=wii_sdk_dolphin_cflags),
                Object(Equivalent, "revolution/OS/OSMemory.c"),
                Object(Equivalent, "revolution/OS/os_memory_mapping.s", add_to_all=False),
                Object(Matching, "revolution/OS/OSReboot.c"),
                Object(Matching, "revolution/OS/OSReset.c"),
                Object(Equivalent, "revolution/OS/OS.c", cflags=wii_sdk_dolphin_cflags),
                Object(Equivalent, "revolution/OS/os_boot_fpu.s", add_to_all=False),
                Object(Equivalent, "revolution/OS/OSExec.c"),
                Object(Equivalent, "revolution/OS/os_exec_run.s", add_to_all=False),
                Object(Matching, "revolution/OS/OSUtf.c"),
                Object(Matching, "revolution/OS/OSIpc.c"),
                Object(Matching, "revolution/OS/OSStateTM.c"),
                Object(Matching, "revolution/OS/OSPlayRecord.c"),
                # retail has no out-of-line copies of the small resource/caller helpers but keeps
                # NWC24iRequestShutdown and NWC24iSetRtcCounter_ as calls; this build expands those two as well
                Object(NonMatching, "revolution/OS/OSNet.c"),
                Object(Matching, "revolution/OS/OSNandbootInfo.c"),
                Object(Matching, "revolution/OS/OSPlayTime.c"),
                Object(Matching, "revolution/OS/OSLaunch.c"),
                Object(Matching, "revolution/MTX/quat.c"),
                Object(Matching, "revolution/DVD/dvdfs.c"),
                Object(Matching, "revolution/DVD/dvd.c"),
                Object(Matching, "revolution/DVD/dvderror.c"),
                Object(Matching, "revolution/DVD/dvdidutils.c"),
                Object(Matching, "revolution/DVD/dvdFatal.c"),
                Object(Matching, "revolution/DVD/dvdDeviceError.c"),
                Object(Matching, "revolution/DVD/dvd_broadway.c"),
                Object(Matching, "revolution/VI/vi.c"),
                Object(NonMatching, "revolution/VI/i2c.c"),
                Object(Matching, "revolution/VI/vi3in1.c"),
                Object(Equivalent, "revolution/BASE/ppc_registers.s", add_to_all=False),
                Object(Equivalent, "revolution/BASE/PPCArch.c"),
                Object(Equivalent, "revolution/BASE/ppc_fp_mode.s", add_to_all=False),
                Object(Equivalent, "revolution/BASE/ppc_register_helpers.s", add_to_all=False),
                Object(Equivalent, "revolution/DB/db.c"),
                Object(Equivalent, "revolution/DB/db_exception_entry.s", add_to_all=False),
                # The C rotation wrappers separate three runs of Gekko paired-single code.
                Object(
                    Equivalent,
                    "revolution/MTX/mtx_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym MTX_PAIRED_SECTION=0"],
                ),
                Object(Equivalent, "revolution/MTX/mtx.c"),
                Object(
                    Equivalent,
                    "revolution/MTX/mtx_paired_rotation.s",
                    source="revolution/MTX/mtx_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym MTX_PAIRED_SECTION=1"],
                ),
                Object(Equivalent, "revolution/MTX/mtx_rot_axis.c"),
                Object(
                    Equivalent,
                    "revolution/MTX/mtx_paired_affine.s",
                    source="revolution/MTX/mtx_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym MTX_PAIRED_SECTION=2"],
                ),
                Object(Equivalent, "revolution/MTX/mtx_view.c"),
                # The paired-single routines share mtx44.c's compiler literal pool in retail.
                Object(Equivalent, "revolution/MTX/mtx44_paired.s", add_to_all=False),
                Object(Equivalent, "revolution/MTX/mtx44.c"),
                # GC SDK source; the Wii SDK's mtxvec unit is a different function set.
                Object(NonMatching, "dolphin/mtx/mtxvec.c"),
                # Two scalar C units separate the three runs of paired-single vector code.
                Object(
                    Equivalent,
                    "revolution/MTX/vec_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym VEC_PAIRED_SECTION=0"],
                ),
                Object(Matching, "revolution/MTX/vec.c"),
                Object(
                    Equivalent,
                    "revolution/MTX/vec_paired_cross.s",
                    source="revolution/MTX/vec_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym VEC_PAIRED_SECTION=1"],
                ),
                Object(Matching, "revolution/MTX/vec_reflect.c"),
                Object(
                    Equivalent,
                    "revolution/MTX/vec_paired_distance.s",
                    source="revolution/MTX/vec_paired.s",
                    add_to_all=False,
                    extra_asflags=["--defsym VEC_PAIRED_SECTION=2"],
                ),
                Object(Matching, "revolution/PAD/Pad.c"),
                Object(Matching, "revolution/DVD/dvdqueue.c"),
                Object(Equivalent, "revolution/AI/ai.c"),
                Object(Equivalent, "revolution/AI/ai_callback_stack.s", add_to_all=False),
                # -schedule off for this file, as the SDK decomps have it:
                # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/configure.py#L955-L956
                # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L1375
                Object(Matching, "revolution/EXI/EXIBios.c", extra_cflags=["-schedule off"]),
                Object(Matching, "revolution/EXI/EXIUart.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/EXI/EXICommon.c"),
                Object(Matching, "revolution/SI/SIBios.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "dolphin/si/SISamplingRate.c"),
                Object(Matching, "revolution/ARC/arc.c"),
                Object(Matching, "revolution/AX/AXAux.c"),
                Object(Matching, "revolution/AXFX/AXFXHooks.c"),
                Object(Matching, "revolution/AX/AXCL.c"),
                Object(Matching, "revolution/AX/AXComp.c"),
                Object(Matching, "revolution/AX/AXAlloc.c"),
                Object(Matching, "revolution/AX/AXOut.c"),
                Object(Matching, "revolution/AX/AXProf.c"),
                Object(Matching, "revolution/AX/AXVPB.c"),
                Object(Matching, "revolution/AX/AXSPB.c"),
                Object(Matching, "revolution/AXFX/AXFXReverbHi.c"),
                Object(Equivalent, "revolution/AXFX/AXFXReverbHiExp.c"),
                Object(Equivalent, "revolution/AXFX/AXFXReverbHiExpDpl2.c"),
                Object(Matching, "revolution/DSP/dsp.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/DSP/dsp_debug.c", cflags=wii_sdk_dolphin_cflags),
                Object(Equivalent, "revolution/DSP/dsp_task.c", cflags=wii_sdk_dolphin_cflags),
                Object(Matching, "revolution/WENC/wenc.c"),
                Object(Matching, "revolution/EUART/euart.c"),
                Object(Matching, "revolution/FS/fs.c"),
                Object(Matching, "revolution/IPC/ipcMain.c"),
                Object(Matching, "revolution/IPC/ipcclt.c"),
                Object(Matching, "revolution/IPC/memory.c"),
                Object(Matching, "revolution/IPC/ipcProfile.c"),
                Object(Matching, "revolution/NAND/nand.c"),
                Object(Matching, "revolution/NAND/NANDOpenClose.c"),
                Object(Matching, "revolution/NAND/NANDCore.c"),
                Object(Matching, "revolution/NAND/NANDLogging.c"),
                Object(Matching, "revolution/SC/scsystem.c"),
                Object(Matching, "revolution/SC/scapi.c"),
                Object(Matching, "revolution/SC/scapi_prdinfo.c"),
                # retail's .data ends with the texts of IUSB_RegisterInsertionNotifyWithIdAsync,
                # a function the linker removed and no reference has (see the file)
                Object(Equivalent, "revolution/USB/usb.c"),
                Object(Matching, "revolution/TPL/TPL.c"),
                Object(Equivalent, "revolution/THP/THPDec.c"),
                Object(Matching, "revolution/THP/THPAudio.c"),
                Object(Equivalent, "revolution/OS/__ppc_eabi_init.cpp"),
                Object(Equivalent, "revolution/OS/os_ppc_eabi_init.s", add_to_all=False),
                Object(Matching, "revolution/ESP/esp.c"),
                Object(Matching, "revolution/WPAD/WPAD.c"),
                Object(Matching, "revolution/WPAD/WPADHIDParser.c"),
                Object(Matching, "revolution/WPAD/WPADEncrypt.c"),
                Object(Matching, "revolution/WPAD/WPADMem.c"),
                Object(Matching, "revolution/WPAD/debug_msg.c"),
                Object(Matching, "revolution/KPAD/KPAD.c"),
                # WUD (Wii remote device manager) after wii-ipl's reconstruction, brought to the September 2008
                # build from the disassembly. WUD.c is not linked: retail's .data ends with four strings
                # ("Not Found", "Found the registered WBC\n", "Removed\n", "Not Found WBC\n",
                # 0x8032D6BC-0x8032D700) of a function the linker removed, and no reference has that function
                Object(Equivalent, "revolution/WUD/WUD.c"),
                Object(Matching, "revolution/WUD/WUDHidHost.c"),
                Object(Matching, "revolution/WUD/debug_msg.c"),
                # GX, the Wii's own sources (src/dolphin/gx is the GameCube template), with the library's
                # compiler and flags
                Object(Matching, "revolution/GX/GXInit.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXFifo.c", cflags=wii_sdk_gx_cflags),
                Object(NonMatching, "revolution/GX/GXAttr.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXMisc.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXGeometry.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXFrameBuf.c", cflags=wii_sdk_gx_cflags),
                Object(Equivalent, "revolution/GX/GXLight.c", cflags=wii_sdk_gx_cflags),
                Object(NonMatching, "revolution/GX/GXTexture.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXBump.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXTev.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXPixel.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXDraw.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXDisplayList.c", cflags=wii_sdk_gx_cflags),
                Object(Equivalent, "revolution/GX/GXTransform.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/GX/GXPerf.c", cflags=wii_sdk_gx_cflags),
                Object(Matching, "revolution/MEM/mem_heapCommon.c"),
                Object(Matching, "revolution/MEM/mem_expHeap.c"),
                Object(Matching, "revolution/MEM/mem_frameHeap.c"),
                Object(Matching, "revolution/MEM/mem_allocator.c"),
                Object(Matching, "revolution/MEM/mem_list.c"),
                Object(Matching, "revolution/NAND/NANDSecret.c"),
                Object(Matching, "revolution/NAND/NANDCheck.c"),
            ],
        },
        {
            # NdevExi2A (0x8017B5A4-0x8017C0A8), a library of its own as in
            # https://github.com/xbret/xenoblade/blob/ea25691b2029394ab777bda7060139e517a13cba/configure.py#L890-L899
            # Retail links its unoptimised build: all 31 functions of both files keep their parameters on
            # the stack, count locals down from r31 and call every static helper. The two flags come from
            # that; no reference builds the files this way. ogws and forecast list them under the name of
            # the SDK's debug library, NdevExi2AD:
            # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/configure.py#L945-L946
            # https://github.com/doldecomp/forecast/blob/92a5782ad2ffd30b4d84c17ac9777d696b5a2f17/configure.py#L637-L639
            "lib": "NdevExi2A",
            "mw_version": "GC/3.0a5.2",
            "cflags": [*wii_sdk_cflags, "-O0", "-inline off"],
            "progress_category": "sdk",
            "objects": [
                Object(Matching, "revolution/NdevExi2A/DebuggerDriver.c"),
                Object(NonMatching, "revolution/NdevExi2A/exi2.c"),
            ],
        },
        {
            # MetroTRK ("TRK_Hollywood_Revolution"). Units whose code is the GameCube's build upstream's
            # file; the others have their own file under src/rvl_trk: the Wii build has no MWTRACE calls,
            # numbers its replies (msghndlr.c, after Petari's), knows no ARAM and no DDH, and has
            # TRK_strlen and OutputData.
            # Flags: upstream's for the same files in the GameCube list. Compiler: GC/2.7 as the Wii decomps
            # build MetroTRK (GC/2.6 emits the same bytes in every unit),
            # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/configure.py#L902-L906
            # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L597-L604
            "lib": "TRK_MINNOW_DOLPHIN",
            "mw_version": "GC/2.7",
            "cflags": cflags_trk,
            "progress_category": "runtime",
            "objects": [
                Object(Matching, "TRK_MINNOW_DOLPHIN/mainloop.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/nubevent.c"),
                Object(Matching, "rvl_trk/nubinit.c"),
                Object(Matching, "rvl_trk/msg.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/msgbuf.c"),
                # -sdata 8 on serpoll.c and gdev/main.c as in upstream's GameCube list and in
                # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L462-L496
                # Retail has their 4-byte globals gTRKInputPendingPtr and gIsInitialized in .sbss
                # (0x805A26C8 and 0x805A26D0).
                Object(Matching, "rvl_trk/serpoll.c", extra_cflags=["-sdata 8"]),
                Object(Equivalent, "TRK_MINNOW_DOLPHIN/usr_put.c"),
                Object(Matching, "rvl_trk/dispatch.c"),
                Object(Matching, "rvl_trk/msghndlr.c"),
                Object(NonMatching, "rvl_trk/support.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/mutex_TRK.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/notify.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/flush_cache.c", source="TRK_MINNOW_DOLPHIN/flush_cache.s"),
                Object(Equivalent, "TRK_MINNOW_DOLPHIN/mem_TRK.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/__exception.c", source="TRK_MINNOW_DOLPHIN/__exception.s"),
                Object(Matching, "rvl_trk/string_TRK.c"),
                Object(Equivalent, "TRK_MINNOW_DOLPHIN/trk_target_context.s", add_to_all=False),
                Object(Equivalent, "rvl_trk/targimpl.c"),
                # an assembled file in the original: four trap stubs, built from targsupp.s
                Object(Matching, "rvl_trk/targsupp.c", source="rvl_trk/targsupp.s"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/mpc_7xx_603e.c", source="TRK_MINNOW_DOLPHIN/mpc_7xx_603e.s"),
                Object(Equivalent, "TRK_MINNOW_DOLPHIN/trk_boot.s", add_to_all=False),
                Object(Equivalent, "rvl_trk/dolphin_trk.c"),
                Object(Matching, "rvl_trk/main_TRK.c"),
                Object(Equivalent, "TRK_MINNOW_DOLPHIN/trk_context_load.s", add_to_all=False),
                Object(Equivalent, "rvl_trk/dolphin_trk_glue.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/targcont.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/target_options.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/mslsupp.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/UDP_Stubs.c"),
                Object(Matching, "TRK_MINNOW_DOLPHIN/CircleBuffer.c"),
                Object(Matching, "rvl_trk/gdev/main.c", extra_cflags=["-sdata 8"]),
                Object(Matching, "TRK_MINNOW_DOLPHIN/MWCriticalSection_gc.cpp"),
            ],
        },
        {
            "lib": "Runtime.PPCEABI.H",
            "mw_version": "GC/3.0a5.2",
            "cflags": wii_runtime_cflags,
            "progress_category": "runtime",
            "objects": [
                # The two exception handling files have retail's eleven extabindex records of this library
                # and take the flags upstream's GameCube list gives the same files.
                # https://github.com/xbret/xenoblade/blob/ea25691b2029394ab777bda7060139e517a13cba/configure.py#L766-L771
                # agrees on -Cpp_exceptions on, but gives Gecko_ExceptionPPC.cp no -RTTI on.
                Object(Matching, "rvl_runtime/__mem.c"),
                Object(Matching, "Runtime.PPCEABI.H/__va_arg.c"),
                Object(Matching, "rvl_runtime/global_destructor_chain.c"),
                Object(Matching, "Runtime.PPCEABI.H/NMWException.cp", extra_cflags=["-Cpp_exceptions on"]),
                Object(Equivalent, "Runtime.PPCEABI.H/ptmf.c"),
                Object(Matching, "Runtime.PPCEABI.H/ptmf_call.s", add_to_all=False),
                Object(Matching, "rvl_runtime/runtime.s"),
                Object(Equivalent, "rvl_runtime/__init_cpp_exceptions.cpp"),
                Object(NonMatching, "Runtime.PPCEABI.H/Gecko_ExceptionPPC.cp", extra_cflags=["-Cpp_exceptions on", "-RTTI on"]),
                Object(Matching, "Runtime.PPCEABI.H/GCN_mem_alloc.c"),
            ],
        },
        {
            # The Wii's MSL. The files under src/rvl_msl are after xenoblade's (2009), printf.c and signal.c
            # after Petari's (2007); the others are upstream's GameCube files.
            # Compiler: GC/3.0a3 as the Wii decomps build MSL,
            # https://github.com/doldecomp/ogws/blob/e5a4d369011062fe243aa63f6c2e2853854c395d/configure.py#L835-L837
            # https://github.com/koopthekoopa/wii-ipl/blob/f4c09f4001c5a0b9af734ad1e3f80a54c5e5723c/configure.py#L585-L590
            # https://github.com/projectPiki/pik1wii/blob/0450613e9e29a5ff63ef3bf677f62078cbe66f86/configure.py#L502-L503
            # printf.c (double2hex, __pformatter) differs from retail under it.
            "lib": "MSL_C.PPCEABI.bare.H",
            "mw_version": "GC/3.0a3",
            "cflags": wii_msl_cflags,
            "progress_category": "runtime",
            "objects": [
                Object(Matching, "rvl_msl/alloc.c"),
                Object(Matching, "rvl_msl/ansi_files.c"),
                Object(Matching, "rvl_msl/ansi_fp.c"),
                Object(Matching, "rvl_msl/arith.c"),
                Object(Matching, "rvl_msl/direct_io.c"),
                Object(Matching, "rvl_msl/file_io.c"),
                Object(Matching, "rvl_msl/FILE_POS.c"),
                Object(Matching, "rvl_msl/mbstring.c"),
                Object(Matching, "rvl_msl/math_api.c"),
                Object(Equivalent, "rvl_msl/printf.c"),
                Object(Matching, "rvl_msl/scanf.c"),
                Object(Matching, "rvl_msl/signal.c"),
                Object(Matching, "rvl_msl/string.c"),
                Object(Matching, "rvl_msl/strtoul.c"),
                Object(Matching, "rvl_msl/wstring.c"),
                Object(Matching, "rvl_msl/wchar_io.c"),
                Object(Matching, "rvl_msl/abort_exit_ppc_eabi.c"),
                Object(Matching, "rvl_msl/math_sun.c"),
                Object(Matching, "rvl_msl/extras.c"),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/errno.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/float.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "rvl_msl/mem.c"),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/mem_funcs.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/rand.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/buffer_io.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common/misc_io.c", cflags=wii_msl_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/PPC_EABI/uart_console_io_gcn.c", cflags=wii_msl_shared_cflags),
            ],
        },
        {
            # MSL's math files, the ones without extabindex records
            "lib": "MSL_C.PPCEABI.bare.H (math)",
            "mw_version": "GC/3.0a3",
            "cflags": wii_msl_math_cflags,
            "progress_category": "runtime",
            "objects": [
                Object(Matching, "rvl_msl/e_log10.c"),
                Object(Matching, "rvl_msl/e_pow.c"),
                Object(Matching, "rvl_msl/e_rem_pio2.c"),
                Object(Matching, "rvl_msl/fminmaxdim.c"),
                Object(Matching, "rvl_msl/s_ceil.c"),
                Object(Matching, "rvl_msl/w_log10.c"),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_acos.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_asin.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_atan2.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_fmod.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_log.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/e_sqrt.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_cos.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "rvl_msl/k_rem_pio2.c"),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_sin.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/k_tan.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_atan.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_copysign.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_cos.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_floor.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_frexp.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_ldexp.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_modf.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_sin.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/s_tan.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_acos.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_asin.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_atan2.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_fmod.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_pow.c", cflags=wii_msl_math_shared_cflags),
                Object(Matching, "MSL_C.PPCEABI.bare.H/MSL_Common_Embedded/Math/Double_precision/w_sqrt.c", cflags=wii_msl_math_shared_cflags),
            ],
        },
    ]

    # These SDK assembly units have no separate retail objects.
    wii_asm_units = [
        "revolution/BASE/ppc_registers.s",
        "revolution/BASE/ppc_fp_mode.s",
        "revolution/BASE/ppc_register_helpers.s",
        "revolution/DB/db_exception_entry.s",
        "revolution/OS/os_boot_fpu.s",
        "revolution/OS/os_exception_vectors.s",
        "revolution/OS/os_cache_lines.s",
        "revolution/OS/os_locked_cache.s",
        "revolution/OS/os_context_switch.s",
        "revolution/OS/os_fpu_context.s",
        "revolution/OS/os_interrupt_mask.s",
        "revolution/OS/os_interrupt_entry.s",
        "revolution/OS/os_memory_mapping.s",
        "revolution/OS/os_exec_run.s",
        "revolution/OS/os_ppc_eabi_init.s",
        "revolution/MTX/mtx44_paired.s",
        "revolution/AI/ai_callback_stack.s",
        "TRK_MINNOW_DOLPHIN/trk_target_context.s",
        "TRK_MINNOW_DOLPHIN/trk_boot.s",
        "TRK_MINNOW_DOLPHIN/trk_context_load.s",
    ]

# Optional callback to adjust link order. This can be used to add, remove, or reorder objects.
# This is called once per module, with the module ID and the current link order.
#
# For example, this adds "dummy.c" to the end of the DOL link order if configured with --non-matching.
# "dummy.c" *must* be configured as a Matching (or Equivalent) object in order to be linked.
def link_order_callback(module_id: int, objects: List[str]) -> List[str]:
    if wii:
        return objects + wii_asm_units if config.non_matching and module_id == 0 else objects
    if config.non_matching and module_id == 0:
        # Source-built constructors and destructors emit these ABI symbols.
        # CGs owns the primitive members and emits their weak destructors.
        # The source-built OSMemory.c also defines the protection initializer.
        extracted_only = {
            "game/xobjattachment_rtti.cpp",
            "game/logo_rtti.cpp",
            "game/oxmenu_rtti.cpp",
            "game/title_title_vtable.cpp",
            "game/title_cursor_vtable.cpp",
            "game/title_xobjdemo_vtable.cpp",
            "game/title_xobj_vtable.cpp",
            "game/title_cxobj_vtables.cpp",
            "game/menuex_vtable.cpp",
            "game/menucursor_vtable.cpp",
            "game/cmsg_vtable.cpp",
            "game/drsmenu_vtable.cpp",
            "game/atcmenu_vtables.cpp",
            "game/cscrnwipecircle_rtti.cpp",
            "game/cscrnwipe_rtti.cpp",
            "game/cfboutline_rtti.cpp",
            "game/cthread_vtable.cpp",
            "game/arprecache_vtable.cpp",
            "game/arcacheinfo_vtable.cpp",
            "game/cmovie_vtable.cpp",
            "game/ctrigon_vtable.cpp",
            "game/xobjactor3_vtable.cpp",
            "game/cfbtexeff_vtable.cpp",
            "game/fbsubwin_vtable.cpp",
            "game/fbmirror_vtable.cpp",
            "game/cinterpolationeaseout_dtors.cpp",
            "game/cinterpolationeaseout_rtti.cpp",
            "game/cinterpolationnone_vtable.cpp",
            "game/cvectornoneinterpolation_vtable.cpp",
            "game/cinterfacevectorinterpolation_rtti.cpp",
            "game/cinterfacecameraaction_vtables.cpp",
            "game/cinterpolationlinear_vtable.cpp",
            "game/playerattachmentpaths.cpp",
            "game/cvectoreaseoutdivideinterpolation_vtable.cpp",
            "game/cinterpolationeaseoutdivide_vtable.cpp",
            "game/cjanim_vtable.cpp",
            "game/csound_vtable.cpp",
            "game/xsound_vtable.cpp",
            "game/cjointrot_vtable.cpp",
            "game/params_vtable.cpp",
            "game/xpad_vtable.cpp",
            "game/xobjsound_vtable.cpp",
            "game/memcard_vtable.cpp",
            "game/memcardscan_format.cpp",
            "game/memcardscan_buffer.cpp",
            "game/memcardpreview_buffers.cpp",
            "game/cgenerator_vtable.cpp",
            "game/csounddtor.cpp",
            "game/gameccameraactions_tail.cpp",
            "game/cmotioncontrolcamera_vtable.cpp",
            "game/ccameraactions_vtable.cpp",
            "game/ccameraactionarea_vtable.cpp",
            "game/ccameraactionmap_vtable.cpp",
            "game/ccameraactionreset_vtable.cpp",
            "game/gamecgenerator.cpp",
            "game/cprimitivedtor.cpp",
            "game/cspritedtor.cpp",
            "game/ctiledtor.cpp",
            "game/cgschannelctor.cpp",
            "game/gamecgschan.cpp",
            "game/cfilearchivedtor.cpp",
            "game/cfiletext_rtti.cpp",
            "game/cjarchive_rtti.cpp",
            "game/xobjctor.cpp",
            "game/cevtdtor.cpp",
            "game/clightctor.cpp",
            "game/cptcldtor.cpp",
            "game/cshadowdtor.cpp",
            "game/ctpldtor.cpp",
            "game/gameccamera.cpp",
            "game/gamecfile.cpp",
            "game/gamecobjarchive.cpp",
            "game/gamecoordinfo.cpp",
            "game/gamecstopwatch.cpp",
            "dolphin/os/OSMemory_protection.c",
        }
        objects = [obj for obj in objects if obj not in extracted_only]
        # These SDK assembly units have no separate retail objects.
        return objects + [
            "dolphin/base/ppc_register_helpers.s",
            "dolphin/ai/ai_callback_stack.s",
            "dolphin/os/os_boot_fpu.s",
            "dolphin/os/os_exception_vectors.s",
            "dolphin/os/os_cache_helpers.s",
            "dolphin/os/os_locked_cache.s",
            "dolphin/os/os_context_switch.s",
            "dolphin/os/os_fpu_context.s",
            "dolphin/os/os_exec_run.s",
            "dolphin/os/os_start.s",
            "dolphin/os/os_hot_reset.s",
            "dolphin/os/os_timebase_write.s",
            "dolphin/os/os_fast_cast.s",
        ]
    return objects


config.link_order_callback = link_order_callback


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
if wii:
    config.progress_categories = [
        ProgressCategory("game", "Game Code"),
        ProgressCategory("sdk", "SDK Code"),
        ProgressCategory("nw4r", "NW4R Code"),
        ProgressCategory("runtime", "Runtime Code"),
    ]
config.progress_each_module = args.verbose
config.progress_use_fancy = True
config.progress_code_fancy_frac = 1000
config.progress_code_fancy_item = "Happy Points"
config.progress_data_fancy_frac = 100
config.progress_data_fancy_item = "Utilibots"
config.progress_report_args = [
    "--config functionRelocDiffs=data_value",
]


def append_treemap_step(config: ProjectConfig) -> None:
    # Reports are added after custom project steps.
    report = (config.out_path() / "report.json").as_posix()
    page = (config.build_dir / "treemap.html").as_posix()
    with open("build.ninja", "a", encoding="utf-8") as f:
        f.write(
            f"\n{CONFIGURE_ARGS_PREFIX}{json.dumps(sys.argv[1:])}\n"
            "\n# Local treemap page\n"
            "rule treemap\n"
            f"  command = $python tools/treemap.py --version {config.version} --report $in -o $out\n"
            "  description = TREEMAP $out\n"
            f"build {page}: treemap {report} | tools/treemap.py tools/treemap_layout.py tools/treemap_template.html\n"
            f"default {page}\n"
        )



def add_text_step(config: ProjectConfig) -> None:
    # The game's displayed text is not in the repository: tools/gentext.py reads it
    # from the disc's main.dol into the .inc files src/game/wii/stage_data.cpp includes.
    # restat: an unchanged .inc keeps its time, so nothing recompiles.
    from tools.gentext import table_outputs

    outputs = table_outputs(config.version, Path("."))
    if not outputs:
        return
    dol = Path("orig") / config.version / "sys" / "main.dol"
    command = f"$python tools/gentext.py {config.version}"
    if args.text_dol:
        dol = args.text_dol
        command += f" --dol {dol.as_posix()}"
    config.custom_build_rules = (config.custom_build_rules or []) + [
        {
            "name": "gentext",
            "command": command,
            "description": "GENTEXT $out",
            "restat": True,
        }
    ]
    steps = config.custom_build_steps or {}
    steps.setdefault("pre-compile", []).append(
        {
            "rule": "gentext",
            "outputs": outputs,
            "inputs": [
                dol,
                Path("config") / config.version / "symbols.txt",
                Path("tools/gentext.py"),
            ],
        }
    )
    config.custom_build_steps = steps

if args.mode == "configure":
    if wii:
        add_text_step(config)
    # Write build.ninja and objdiff.json
    generate_build(config)
    append_treemap_step(config)
elif args.mode == "progress":
    # Print progress information
    calculate_progress(config)
else:
    sys.exit("Unknown mode: " + args.mode)
