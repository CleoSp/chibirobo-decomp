import copy
import json
import tempfile
import unittest
import xml.etree.ElementTree as ET
from pathlib import Path
from unittest.mock import patch

import progress
import treemap
import treemap_layout


def payload():
    return {
        "default": "GGTJ01_01",
        "groups": ["game", "SDK"],
        "versions": [
            {"version": "GGTJ01_01", "generated": 1, "units": [
                {"full": "main/Japan", "group": "game", "code": 999,
                 "status": "linked", "fuzzy": 100, "funcs": []},
            ]},
            {"version": "GGTE01", "generated": 2, "units": [
                {"full": "main/empty", "group": "game", "code": 0,
                 "status": "named", "fuzzy": 0, "funcs": []},
                {"full": 'main/unsafe<&"</script><script>alert(1)</script>', "group": "game", "code": 3,
                 "status": "named", "fuzzy": 0, "funcs": [["fn", 4, 3, 0]]},
                {"full": "main/linked", "group": "SDK", "code": 3,
                 "status": "linked", "fuzzy": 100, "funcs": [["done", 8, 3, 100]]},
                {"full": "main/fuzzy", "group": "game", "code": 10,
                 "status": "fuzzy", "fuzzy": 25, "funcs": [["partial", 12, 10, 25]]},
            ]},
        ],
    }


def embedded_data(page):
    start = page.index("const DATA = ") + len("const DATA = ")
    data, _ = json.JSONDecoder().raw_decode(page[start:])
    return data


class RenderTests(unittest.TestCase):
    def test_comparison_source_places_automatically_split_unit_in_its_library(self):
        report_unit = {
            "name": "main/auto_03_800AA070_text",
            "metadata": {"auto_generated": True},
            "measures": {"total_code": "16", "matched_code": "16", "fuzzy_match_percent": 100},
            "functions": [{"name": "partial", "size": "12", "fuzzy_match_percent": 100}],
        }
        unmapped = treemap.unit_from_report(report_unit)
        self.assertEqual((unmapped["group"], unmapped["status"]), ("unmapped DOL", "auto"))
        self.assertEqual(unmapped["code"], 16)
        self.assertIsNone(unmapped["code_match"])

        report_unit["metadata"].update(source_path="src/game/player.cpp", complete=False)
        recovered = treemap.unit_from_report(report_unit)
        self.assertEqual((recovered["group"], recovered["status"]), ("game", "unlinked"))
        self.assertEqual(recovered["code_match"], 100)
        self.assertEqual(recovered["funcs"], [["partial", 0, 12, 100]])
        self.assertFalse(recovered["complete"])

    def test_unlinked_code_and_data_receive_no_progress_credit(self):
        source = payload()
        report_unit = {
            "name": "main/exact_comparison",
            "measures": {"total_code": "8", "matched_code": "8", "total_data": "8",
                         "matched_data": "8", "fuzzy_match_percent": 100},
            "functions": [
                {"name": "exact", "size": "8", "fuzzy_match_percent": 100},
            ],
        }
        units = []
        for metadata in (
            {"source_path": "src/game/exact.cpp", "complete": False},
            {"complete": True},
            {"source_path": "asm/game/exact.s", "complete": True},
            {"source_path": "src/game/exact.cpp", "complete": True, "auto_generated": True},
        ):
            cells = treemap.unit_from_report({**report_unit, "metadata": metadata})
            self.assertFalse(cells["complete"])
            self.assertNotEqual(cells["status"], "linked")
            units.append(cells)
        units.append(treemap.unit_from_report({**report_unit, "metadata": {
            "source_path": "src/game/exact.cpp", "complete": True,
        }}))
        source["versions"][1]["units"] = units
        self.assertEqual(progress.percentages(source), {"linked": 20.0, "data": 20.0})
        rendered = embedded_data(treemap.render_page(source))["versions"][1]["units"]
        self.assertEqual(rendered[0]["funcs"], [["exact", 0, 8, 100]])
        self.assertEqual(rendered[0]["code_match"], 100)
        self.assertEqual(rendered[0]["matched_code"], 8)
        for excluded in rendered[1:3]:
            self.assertIsNone(excluded["code_match"])
            self.assertEqual(excluded["matched_code"], 0)
            self.assertEqual(excluded["funcs"], [["exact", 0, 8]])
        self.assertNotEqual(rendered[0]["color"], rendered[-1]["color"])

    def test_readme_rectangles_match_embedded_usa_map(self):
        source = payload()
        page = treemap.render_page(copy.deepcopy(source))
        data = embedded_data(page)
        self.assertEqual(data["default"], "GGTJ01_01")
        self.assertEqual(data["versions"][0]["version"], "GGTJ01_01")
        usa = next(v for v in data["versions"] if v["version"] == "GGTE01")
        svg = ET.fromstring(progress.svg(source))
        namespace = {"svg": "http://www.w3.org/2000/svg"}
        rectangles = svg.findall("svg:rect", namespace)
        self.assertEqual(len(rectangles), 3)
        self.assertEqual(len(rectangles), len(usa["layouts"]["all"]))
        for name, value in data["map_style"]["svg"].items():
            self.assertEqual(svg.attrib[name], value)
        for rect, (index, *coordinates) in zip(rectangles, usa["layouts"]["all"]):
            self.assertGreater(usa["units"][index]["code"], 0)
            self.assertEqual([float(rect.attrib[key]) for key in ("x", "y", "width", "height")], coordinates)
            self.assertEqual(rect.attrib["fill"], usa["units"][index]["color"])
            self.assertEqual(rect.find("svg:title", namespace).text, usa["units"][index]["full"])
            for name, value in data["map_style"]["rect"].items():
                self.assertEqual(rect.attrib[name], value)

    def test_unsafe_names_are_escaped_and_round_trip(self):
        source = payload()
        name = source["versions"][1]["units"][1]["full"]
        page = treemap.render_page(source)
        self.assertNotIn(name, page)
        self.assertNotIn("</script><script>alert(1)</script>", page)
        self.assertEqual(embedded_data(page)["versions"][1]["units"][1]["full"], name)
        svg = progress.svg(source)
        self.assertNotIn("</script>", svg)
        self.assertIn("&lt;/script&gt;", svg)
        self.assertIn("&amp;", svg)

    def test_local_stamp_ignores_generated_timestamps(self):
        before = payload()
        after = copy.deepcopy(before)
        for version in after["versions"]:
            version["generated"] += 1000
        first_page = treemap.render_page(before)
        second_page = treemap.render_page(after)
        self.assertEqual(before["stamp"], after["stamp"])
        self.assertNotEqual(first_page, second_page)
        self.assertEqual(embedded_data(first_page)["stamp"], before["stamp"])

    def test_local_stamp_tracks_layout_changes(self):
        before = payload()
        after = copy.deepcopy(before)
        treemap.render_page(before)
        original_layout = treemap_layout.layout

        def changed_layout(weights):
            rectangles = original_layout(weights)
            if rectangles:
                rectangles[0][1] += 0.001
            return rectangles

        with patch.object(treemap_layout, "layout", side_effect=changed_layout):
            treemap.render_page(after)
        self.assertNotEqual(before["stamp"], after["stamp"])

    def test_local_stamp_tracks_function_changes(self):
        before = payload()
        after = copy.deepcopy(before)
        after["versions"][1]["units"][1]["funcs"][0][0] = "renamed"
        treemap.render_page(before)
        treemap.render_page(after)
        self.assertNotEqual(before["stamp"], after["stamp"])
        stamp = after["stamp"]
        treemap.render_page(after)
        self.assertEqual(after["stamp"], stamp)


class ProgressUpdateTests(unittest.TestCase):
    def test_update_preserves_snapshot_if_source_changes_during_verification(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "configure.py"
            source.write_text("# before\n", encoding="utf-8")
            snapshot = root / "progress" / "data.json"
            snapshot.parent.mkdir()
            snapshot.write_text("previous snapshot", encoding="utf-8")
            report = root / "build" / "GGTE01" / "report.json"
            report.parent.mkdir(parents=True)
            report.write_text('{"units":[]}', encoding="utf-8")

            def build(versions, all_source):
                self.assertTrue(all_source)
                source.write_text("# after\n", encoding="utf-8")
                return {version: True for version in versions}

            with (
                patch.object(progress, "ROOT", root),
                patch.object(progress, "SNAPSHOT", snapshot),
                patch.object(progress.check_versions, "check", side_effect=build),
                self.assertRaisesRegex(ValueError, "source changed during verification"),
            ):
                progress.update(["GGTE01"])

            self.assertEqual(snapshot.read_text(encoding="utf-8"), "previous snapshot")


if __name__ == "__main__":
    unittest.main()
