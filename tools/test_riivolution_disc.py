import struct
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path

from tools.riivolution_disc import PatchError, lookup, patch_tree, selected_patches

TEXT_ADDR, DATA_ADDR = 0x80003100, 0x80004000


def fake_dol(fill: int) -> bytes:
    """A DOL with one text section (0x20 bytes) and one data section (0x10 bytes)."""
    offsets, addrs, sizes = [0] * 18, [0] * 18, [0] * 18
    offsets[0], addrs[0], sizes[0] = 0x100, TEXT_ADDR, 0x20
    offsets[7], addrs[7], sizes[7] = 0x120, DATA_ADDR, 0x10
    header = struct.pack(">18I18I18I", *offsets, *addrs, *sizes).ljust(0x100, b"\0")
    return header + bytes([fill]) * 0x30


PATCH = """<wiidisc version="1" root="/Mod_eng">
  <id game="R24"><region type="J" /></id>
  <options><section name="S">
    <option name="English" id="eng" default="1"><choice name="On"><patch id="main" /></choice></option>
  </section></options>
  <patch id="main">
    <file disc="main.dol" external="main.dol" />
    <folder disc="/BIN/" external="BIN/" />
    {extra}
  </patch>
</wiidisc>"""


class PatchTreeTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        self.sd, self.tree = root / "sd", root / "disc"
        for path, data in {
            self.tree / "sys/boot.bin": b"R24J01\0\0",
            self.tree / "sys/main.dol": fake_dol(0x11),
            self.tree / "files/bin/a.bin": b"old",
            self.tree / "files/bin/sub/b.bin": b"old",
            self.sd / "MOD_ENG/main.dol": fake_dol(0x22),
            self.sd / "MOD_ENG/bin/A.BIN": b"new a",
            self.sd / "MOD_ENG/bin/sub/b.bin": b"new b",
            self.sd / "MOD_ENG/bin/extra.bin": b"not on the disc",
            self.sd / "MOD_ENG/value.bin": b"\xca\xfe",
        }.items():
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)

    def run_patch(self, extra="", picks=None):
        disc = ET.fromstring(PATCH.format(extra=extra))
        return patch_tree(disc, selected_patches(disc, picks or {}), self.sd, self.tree)

    def dol(self) -> bytes:
        return (self.tree / "sys/main.dol").read_bytes()

    def test_default_choice_replaces_files_ignoring_case(self):
        p = self.run_patch()
        self.assertEqual(self.dol(), fake_dol(0x22))
        self.assertEqual((self.tree / "files/bin/a.bin").read_bytes(), b"new a")
        self.assertEqual((self.tree / "files/bin/sub/b.bin").read_bytes(), b"new b")
        self.assertFalse((self.tree / "files/bin/extra.bin").exists())
        self.assertEqual((p.replaced, p.skipped), (3, 1))

    def test_create_adds_files(self):
        self.run_patch('<folder disc="/bin" external="bin" create="true" />')
        self.assertEqual((self.tree / "files/bin/extra.bin").read_bytes(), b"not on the disc")

    def test_disabled_choice_changes_nothing(self):
        self.run_patch(picks={"English": "Disabled"})
        self.assertEqual(self.dol(), fake_dol(0x11))

    def test_memory_patch_goes_to_the_dol_offset(self):
        self.run_patch(
            '<memory offset="0x80004004" value="DEADBEEF" original="22222222" />'
            '<memory offset="80003100" valuefile="value.bin" />'
            '<memory offset="0x80004008" value="01" original="33" />'
        )
        dol = self.dol()
        self.assertEqual(dol[0x124:0x128], b"\xde\xad\xbe\xef")
        self.assertEqual(dol[0x100:0x103], b"\xca\xfe\x22")
        self.assertEqual(dol[0x128], 0x22)  # original did not match: left alone

    def test_refused(self):
        for extra in (
            '<memory offset="0x80500000" value="00" />',  # a REL or the heap
            '<memory offset="0x8000400E" value="00000000" />',  # runs past the section
            '<memory offset="0x80003100" value="00" search="true" />',
            '<savegame external="/save" />',
            '<dlc disc="/x" external="/y" />',
            '<file disc="/bin/a.bin" external="bin/a.bin" offset="0x10" />',
            '<folder external="bin" />',
            '<file disc="/../../escape" external="main.dol" create="true" />',
        ):
            with self.subTest(extra=extra), self.assertRaises(PatchError):
                self.run_patch(extra)

    def test_bad_choice_and_other_disc_refused(self):
        with self.assertRaises(PatchError):
            self.run_patch(picks={"English": "Klingon"})
        with self.assertRaises(PatchError):
            self.run_patch(picks={"Nope": "On"})
        (self.tree / "sys/boot.bin").write_bytes(b"R24E01\0\0")
        with self.assertRaises(PatchError):
            self.run_patch()

    def test_lookup_keeps_spelling_of_missing_parts(self):
        self.assertEqual(lookup(self.tree, "/FILES/Bin/New.bin"), self.tree / "files/bin/New.bin")


if __name__ == "__main__":
    unittest.main()
