"""Run with python -B work/hd-packs/test_check.py. Uses only synthetic file names."""
import tempfile
import unittest
from pathlib import Path

import check


class Contract(unittest.TestCase):
    def setUp(self):
        self.config = check.data("profiles.json")
        self.survey = check.data("survey.json")
        self.example = check.data("manifest.example.json")
        self.rows = check.read_rooms()

    def test_records(self):
        check.check_profiles(self.config, self.survey)
        check.check_rooms(self.rows, self.example)

    def test_alternative_room_cannot_win_even_if_profile_matches(self):
        row = next(r for r in self.rows if r["atlas_id"] == "B34")
        row.update(donor="RE3", hd_profile="RE3", physical="R118")
        with self.assertRaisesRegex(ValueError, "owner decision"):
            check.check_rooms(self.rows, self.example)

    def test_hd_must_stay_on(self):
        for field in ("enabled", "keepEnabledOnFallback"):
            for value in (False, 1):
                with self.subTest(field=field, value=value):
                    config = check.data("profiles.json")
                    config["roomDefaults"]["hd"][field] = value
                    with self.assertRaisesRegex(ValueError, "HD on"):
                        check.check_profiles(config, self.survey)

    def test_example_cannot_switch_hd_off(self):
        self.example["hd"]["enabled"] = False
        with self.assertRaisesRegex(ValueError, "keep HD enabled"):
            check.check_rooms(self.rows, self.example)

    def test_default_requires_donor(self):
        self.config["roomDefaults"]["hd"]["profileSource"] = "hero"
        with self.assertRaisesRegex(ValueError, "use donor"):
            check.check_profiles(self.config, self.survey)

    def test_local_override(self):
        self.config["roomDecisions"]["B18"] = {"hd": {"enabled": False}}
        with self.assertRaisesRegex(ValueError, "B18: local HD override"):
            check.check_profiles(self.config, self.survey)

    def test_each_room_requires_enabled_hd_and_its_own_game(self):
        for i, room in enumerate(self.rows):
            other = "RE3" if room["donor"] == "RE2" else "RE2"
            for field, value, error in (("hd_enabled_by_default", "false", "HD must default"),
                                        ("hd_profile", other, "donor/HD")):
                with self.subTest(room=room["atlas_id"], field=field):
                    rows = self.rows.copy()
                    rows[i] = {**room, field: value}
                    with self.assertRaisesRegex(ValueError, room["atlas_id"] + ": " + error):
                        check.check_rooms(rows, self.example)

    def test_mixed_example(self):
        self.example["views"][0]["candidates"][0]["profile"] = "RE3/SHDP/2.0"
        with self.assertRaisesRegex(ValueError, "only RE2"):
            check.check_rooms(self.rows, self.example)

    def test_missing_release(self):
        del self.config["profiles"]["RE2/SHDP/2.0-hotfix"]
        with self.assertRaisesRegex(ValueError, "release list"):
            check.check_profiles(self.config, self.survey)

    def test_wrong_layer(self):
        self.config["profiles"]["RE3/TeamX/20220716"]["masks"] = ["hires/mask"]
        with self.assertRaisesRegex(ValueError, "mask/skin"):
            check.check_profiles(self.config, self.survey)


class Layout(unittest.TestCase):
    def setUp(self):
        self.key = "RE3/SHDP/2.0"
        self.files = ["hires/bgd/00000001_8E.webp", "hires/slide/00000001_8E.webp",
                      "hires/mask0/00000002.webp", "hires/mask1/00000003.webp",
                      "DATA_A/BSS/R00000.JPG"]
        self.cache = "hires/cache/ROOM0000.dat"
        self.profile = {
            "root": "Packs/" + self.key + "/",
            "webpByFolder": {p.rsplit("/", 1)[0]: 1 for p in self.files[:-1]},
            "jpgExtras": [self.files[-1]], "graphicsPathsSHA256": check.digest(self.files),
            "optionalCache": {"count": 1, "pathsSHA256": check.digest([self.cache])},
        }

    def test_names_and_optional_cache(self):
        self.assertEqual(check.check_files(self.profile, reversed(self.files)), (5, 0))
        self.assertEqual(check.check_files(self.profile, self.files + [self.cache]), (5, 1))

    def test_reject_renames(self):
        for changed in ("hires/bgd/00000001.webp", "hires/bgd/00000001_8e.webp",
                        "hires/bgd/1_8E.webp", "hires/BGD/00000001_8E.webp", "00000001_8E.webp"):
            with self.subTest(changed=changed), self.assertRaises(ValueError):
                check.check_files(self.profile, [changed] + self.files[1:])

    def test_missing_mask_or_jpg(self):
        for i in [2, 3, 4]:
            with self.subTest(i=i), self.assertRaises(ValueError):
                check.check_files(self.profile, self.files[:i] + self.files[i+1:])

    def test_reject_duplicates_and_escape(self):
        for name in [self.files[0], self.files[0].lower(), "../outside", "E:/other", r"hires\bad"]:
            with self.subTest(name=name), self.assertRaises(ValueError):
                check.check_files(self.profile, self.files + [name])

    def test_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "Packs"
            for name in self.files:
                path = root / self.key / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            profiles = {self.key: self.profile}
            self.assertEqual(check.installed(root, profiles), {self.key: (5, 0)})
            (root / "hires").mkdir()
            with self.assertRaisesRegex(ValueError, "unknown release"):
                check.installed(root, profiles)


if __name__ == "__main__":
    unittest.main()
