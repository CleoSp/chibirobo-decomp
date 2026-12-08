#!/usr/bin/env python3
"""Apply a Riivolution disc patch to a Wii disc image, written as a new image.

Riivolution swaps files and writes memory while the game runs. This makes the same
changes once, on a copy: it extracts the image's data partition (wit, or dtk for
RVZ), replaces files and folders as the patch's <file> and <folder> elements say,
writes its <memory> patches into main.dol, and has wit build a new, fake-signed
image. The input image is never written to.

Refused, because they cannot be done on the disc: <savegame>, memory patches outside
main.dol (RELs, the heap, .bss), searched or Ocarina memory patches, partial file
patches, macros and any element this does not know.

Usage: riivolution_disc.py IMAGE PATCH.xml SD_ROOT OUT [--choice OPTION=CHOICE]...
SD_ROOT is the folder the patch expects as the SD card's root (the one holding
riivolution/). An option left out takes its default choice.
"""

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from gentext import dol_sections  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
# wit picks the image type by option, not by the file name
WIT_TYPES = {".iso": "--iso", ".wbfs": "--wbfs", ".ciso": "--ciso", ".wia": "--wia"}
MEMORY_ATTRS = {"offset", "value", "valuefile", "original"}


class PatchError(Exception):
    pass


def lookup(base: Path, rel: str) -> Path:
    """`rel` under `base`, each part matched regardless of case as the disc and the SD card do;
    parts that do not exist keep the spelling given."""
    at = base
    for part in (p for p in rel.split("/") if p):
        if part == "..":
            raise PatchError(f"{rel}: '..' is not allowed in a patch path")
        found = next((e for e in at.iterdir() if e.name.lower() == part.lower()), None) if at.is_dir() else None
        at = found or at / part
    return at


def selected_patches(disc: ET.Element, picks: dict) -> list:
    """Ids of the patches the options turn on. `picks` maps an option's name or id to a choice
    name or "Disabled"; any other option takes its default (1-based, 0 = disabled)."""
    if disc.find(".//macro") is not None:
        raise PatchError("<macro> options are not supported")
    ids, used = [], set()
    for option in disc.iter("option"):
        choices = option.findall("choice")
        key = next((k for k in picks if k in (option.get("name"), option.get("id"))), None)
        if key is None:
            index = int(option.get("default", "0"))
            choice = choices[index - 1] if index else None
        else:
            used.add(key)
            choice = next((c for c in choices if c.get("name") == picks[key]), None)
            if choice is None and picks[key].lower() != "disabled":
                names = ", ".join(repr(c.get("name")) for c in choices)
                raise PatchError(f"option {key!r} has no choice {picks[key]!r} (choices: {names}, 'Disabled')")
        for ref in choice.findall("patch") if choice is not None else []:
            if len(ref):
                raise PatchError(f"patch {ref.get('id')!r}: macro parameters are not supported")
            ids.append(ref.get("id"))
    if set(picks) - used:
        raise PatchError(f"no such option: {', '.join(sorted(set(picks) - used))}")
    return ids


def check_id(disc: ET.Element, boot: bytes) -> None:
    """Refuse an image the patch's <id> does not name."""
    ident = disc.find("id")
    if ident is None:
        return
    game = boot[:6].decode("ascii", "replace")
    ok = game.startswith(ident.get("game", "")) and game[4:].startswith(ident.get("developer", ""))
    regions = [r.get("type") for r in ident.findall("region")]
    ok = ok and (not regions or game[3] in regions)
    for attr, at in (("disc", 6), ("version", 7)):
        ok = ok and (ident.get(attr) is None or int(ident.get(attr), 0) == boot[at])
    if not ok:
        raise PatchError(f"the patch is not for this image ({game}, disc {boot[6]}, version {boot[7]})")


def dol_offset(dol: bytes, addr: int, size: int) -> int:
    for a, s, o in dol_sections(dol):
        if a <= addr and addr + size <= a + s:
            return o + addr - a
    raise PatchError(
        f"memory 0x{addr:08X}: not in main.dol's sections; a REL, the heap or .bss cannot be patched on the disc"
    )


def whole_file_only(el: ET.Element) -> None:
    if int(el.get("offset", "0"), 0) or int(el.get("length", "0"), 0) or el.get("resize", "true").lower() != "true":
        raise PatchError(f"<{el.tag} disc={el.get('disc')!r}>: offset, length and resize are not supported")


class Patcher:
    def __init__(self, sd: Path, tree: Path):
        self.sd, self.tree, self.files = sd, tree, tree / "files"
        self.replaced = self.skipped = 0

    def external(self, base: str, path: str) -> Path:
        """A path on the SD card: absolute, or relative to the patch's root."""
        found = lookup(self.sd, path if path.startswith("/") else f"{base}/{path}")
        # a downloaded patch must not pull other files from this computer onto the disc
        if found.exists() and not found.resolve().is_relative_to(self.sd.resolve()):
            raise PatchError(f"{found}: leads out of the SD root")
        return found

    def put(self, source: Path, target: Path, create: bool) -> None:
        if not target.is_file() and not create:
            self.skipped += 1
            print(f"skipped {source}: the disc has no {target.relative_to(self.tree)}")
            return
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, target)
        self.replaced += 1

    def file(self, el: ET.Element, base: str) -> None:
        whole_file_only(el)
        source = self.external(base, el.get("external", ""))
        if not source.is_file():
            raise PatchError(f"<file>: {source} is missing")
        disc = el.get("disc", "")
        if disc.lower() == "main.dol":
            target = self.tree / "sys" / "main.dol"
        elif disc.startswith("/"):
            target = lookup(self.files, disc)
        else:  # a bare name stands for the disc file of that name, wherever it is
            found = [p for p in self.files.rglob("*") if p.is_file() and p.name.lower() == disc.lower()]
            if len(found) != 1:
                raise PatchError(f"<file disc={disc!r}>: {len(found)} files of that name on the disc, not one")
            target = found[0]
        self.put(source, target, el.get("create", "false").lower() == "true")

    def folder(self, el: ET.Element, base: str) -> None:
        whole_file_only(el)
        if el.get("disc") is None:
            raise PatchError("<folder> without disc= (files matched by name anywhere) is not supported")
        source = self.external(base, el.get("external", ""))
        if not source.is_dir():
            raise PatchError(f"<folder>: {source} is missing")
        dest = lookup(self.files, el.get("disc"))
        create = el.get("create", "false").lower() == "true"
        entries = source.rglob("*") if el.get("recursive", "true").lower() == "true" else source.glob("*")
        for entry in sorted(p for p in entries if p.is_file()):
            if not entry.resolve().is_relative_to(self.sd.resolve()):
                raise PatchError(f"{entry}: leads out of the SD root")
            self.put(entry, lookup(dest, entry.relative_to(source).as_posix()), create)

    def memory(self, dol: bytearray, el: ET.Element, base: str) -> bool:
        extra = set(el.attrib) - MEMORY_ATTRS
        if extra:
            raise PatchError(f"<memory offset={el.get('offset')!r}>: {', '.join(sorted(extra))} not supported")
        addr = int(el.get("offset", ""), 16)
        if el.get("value") is not None:
            value = bytes.fromhex(el.get("value"))
        else:
            value = self.external(base, el.get("valuefile", "")).read_bytes()
        at = dol_offset(dol, addr, len(value))
        original = bytes.fromhex(el.get("original", ""))
        if original and dol[at : at + len(original)] != original:
            # Riivolution leaves memory alone when the original bytes differ
            print(f"skipped memory 0x{addr:08X}: main.dol does not hold the original bytes")
            return False
        dol[at : at + len(value)] = value
        return True


def plan(disc: ET.Element, ids: list) -> list:
    """(element, external root) of each patch element in order, after refusing what cannot be done."""
    patches = {p.get("id"): p for p in disc.findall("patch")}
    steps = []
    for pid in ids:
        if pid not in patches:
            raise PatchError(f"no <patch id={pid!r}>")
        base = patches[pid].get("root", disc.get("root", ""))
        for el in patches[pid]:
            if el.tag == "savegame":
                raise PatchError("<savegame> redirects saves while the game runs; nothing of it goes onto a disc")
            if el.tag not in ("file", "folder", "memory"):
                raise PatchError(f"<{el.tag}> is not supported")
            steps.append((el, base))
    return steps


def patch_tree(disc: ET.Element, ids: list, sd: Path, tree: Path) -> Patcher:
    """Apply the patches to an extracted data partition (sys/, files/): files and folders in
    document order, then memory patches on the resulting main.dol, as Riivolution does."""
    steps = plan(disc, ids)
    check_id(disc, (tree / "sys" / "boot.bin").read_bytes())
    p = Patcher(sd, tree)
    for el, base in steps:
        if el.tag != "memory":
            getattr(p, el.tag)(el, base)
    dol_path = tree / "sys" / "main.dol"
    dol = bytearray(dol_path.read_bytes())
    if sum(p.memory(dol, el, base) for el, base in steps if el.tag == "memory"):
        dol_path.write_bytes(dol)
    return p


def tool(given, name: str, fallback: Path | None = None) -> str:
    found = given or shutil.which(name) or fallback
    if found is None or not Path(found).is_file():
        raise PatchError(f"{name} not found (tried {found or 'PATH'}); pass --{name}")
    return str(found)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("image", type=Path, help="Wii disc image: ISO, WBFS, CISO, WIA, WDF, or RVZ (read by dtk)")
    parser.add_argument("xml", type=Path, help="the patch's Riivolution XML")
    parser.add_argument("sd", type=Path, help="the patch's SD card root")
    parser.add_argument("out", type=Path, help="new image: .iso, .wbfs, .ciso or .wia")
    parser.add_argument("--choice", action="append", default=[], metavar="OPTION=CHOICE")
    parser.add_argument("--wit", type=Path)
    parser.add_argument("--dtk", type=Path)
    args = parser.parse_args()
    for c in args.choice:
        if "=" not in c:
            parser.error(f"--choice {c!r}: expected OPTION=CHOICE")
    try:
        picks = dict(c.split("=", 1) for c in args.choice)
        if args.out.suffix.lower() not in WIT_TYPES:
            raise PatchError(f"{args.out}: the name must end in {', '.join(WIT_TYPES)}")
        if args.out.exists():
            raise PatchError(f"{args.out} exists; remove it first")
        disc = ET.parse(args.xml).getroot()
        if disc.tag != "wiidisc":
            raise PatchError(f"{args.xml}: not a Riivolution patch")
        ids = selected_patches(disc, picks)
        plan(disc, ids)
        wit = tool(args.wit, "wit")
        args.out.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.out.parent, prefix=".riivolution-") as work:
            tree = Path(work) / "disc"
            if args.image.suffix.lower() == ".rvz":
                dtk = tool(args.dtk, "dtk", ROOT / "build" / "tools" / ("dtk.exe" if os.name == "nt" else "dtk"))
                subprocess.run([dtk, "disc", "extract", "-q", str(args.image), str(tree)], check=True)
            else:
                subprocess.run([wit, "extract", "-q", "--psel", "data", str(args.image), str(tree)], check=True)
            p = patch_tree(disc, ids, args.sd, tree)
            print(f"{p.replaced} file(s) replaced or added, {p.skipped} skipped")
            subprocess.run([wit, "copy", "-q", WIT_TYPES[args.out.suffix.lower()], str(tree), str(args.out)], check=True)
    except (PatchError, OSError, ValueError, IndexError, ET.ParseError) as e:
        sys.exit(f"riivolution_disc: {e}")


if __name__ == "__main__":
    main()
