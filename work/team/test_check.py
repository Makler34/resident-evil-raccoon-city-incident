"""Проверки правил приёмки на временных файлах, без запуска игры."""
import json
from pathlib import Path
import tempfile
import tomllib
import unittest

from check import check, sha256


class TeamTest(unittest.TestCase):
    def test_project_roles(self):
        root = Path(__file__).resolve().parents[2]
        manager = (root / "AGENTS.override.md").read_text(encoding="utf-8")
        for name in ("rc_researcher", "rc_developer", "rc_tester"):
            path = root / ".codex" / "agents" / f"{name}.toml"
            role = tomllib.loads(path.read_text(encoding="utf-8"))
            self.assertEqual(role["name"], name)
            self.assertIn(name, manager)
            for field in ("description", "developer_instructions"):
                self.assertTrue(role[field].strip())


class ReportTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        folder = root / "round-01"
        folder.mkdir()
        self.plan = root / "plan.json"
        self.report = folder / "qa.json"
        self.build = root / "candidate.exe"
        self.build.write_bytes(b"fixture")
        (folder / "test.log").write_bytes(b"fixture")
        (folder / "frame.bmp").write_bytes(b"fixture")
        self.criteria = [
            dict(id="A", method="demo", source="launch", scenario="run checks"),
            dict(id="B", method="visual", source="view", scenario="inspect frame"),
        ]
        self.qa = dict(role="rc_tester", build_sha256=sha256(self.build),
                       verdict="APPROVED", open=[], results=[
                           dict(id="A", method="demo", status="PASS",
                                observed="exit 0", evidence=["test.log"]),
                           dict(id="B", method="visual", status="PASS",
                                observed="visible", evidence=["frame.bmp"]),
                       ])
        self.save_plan()

    def save_plan(self):
        self.plan.write_text(json.dumps(dict(criteria=self.criteria)), encoding="utf-8")
        self.qa["plan_sha256"] = sha256(self.plan)

    def verify(self):
        self.report.write_text(json.dumps(self.qa), encoding="utf-8")
        return check(self.plan, self.report, self.build)

    def test_complete(self):
        self.assertEqual(self.verify(), 2)

    def test_changed_build(self):
        self.build.write_bytes(b"another build")
        self.assertRaises(ValueError, self.verify)

    def test_changed_plan(self):
        self.plan.write_text(self.plan.read_text() + " ")
        self.assertRaises(ValueError, self.verify)

    def test_no_visual_in_plan(self):
        self.criteria.pop()
        self.qa["results"].pop()
        self.save_plan()
        self.assertRaises(ValueError, self.verify)

    def test_missing_result(self):
        self.qa["results"].pop()
        self.assertRaises(ValueError, self.verify)

    def test_duplicate_id(self):
        self.qa["results"].append(self.qa["results"][0])
        self.assertRaises(ValueError, self.verify)

    def test_incomplete_or_wrong_method(self):
        row = self.qa["results"][1]
        for field, value in [("status", "NOT_RUN"), ("status", "BLOCKED"),
                             ("status", "FAIL"), ("observed", ""), ("method", "archive")]:
            with self.subTest(field=field, value=value):
                original = row[field]
                row[field] = value
                self.assertRaises(ValueError, self.verify)
                row[field] = original

    def test_missing_or_unrelated_evidence(self):
        (self.report.parent / "empty.bmp").touch()
        (self.plan.parent / "old.bmp").write_bytes(b"old")
        for proof in ([], ["missing.bmp"], ["empty.bmp"], ["../old.bmp"], ["test.log"]):
            with self.subTest(proof=proof):
                self.qa["results"][1]["evidence"] = proof
                self.assertRaises(ValueError, self.verify)

    def test_unresolved_or_self_approved(self):
        for field, value in [("open", ["QA-01"]), ("role", "rc_developer"),
                             ("verdict", "BLOCKED"), ("verdict", "CHANGES_REQUESTED")]:
            with self.subTest(field=field, value=value):
                original = self.qa[field]
                self.qa[field] = value
                self.assertRaises(ValueError, self.verify)
                self.qa[field] = original


if __name__ == "__main__":
    unittest.main(verbosity=2)
