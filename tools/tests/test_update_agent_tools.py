"""Exercise the agent reference check offline."""

from contextlib import redirect_stdout
from io import StringIO
import json
from pathlib import Path
import runpy
import unittest


check = runpy.run_path(str(Path(__file__).resolve().parents[1] / "update-agent-tools.py"))["check"]


class AgentReferenceTest(unittest.TestCase):
    def setUp(self):
        self.old = "a" * 40
        self.new = "b" * 40
        self.source = {"repository": "example/project", "reviewed": self.old,
                       "paths": ["one/SKILL.md", "two/SKILL.md"]}
        self.responses = {
            "https://api.github.com/repos/example/project/git/ref/heads/main":
                json.dumps({"object": {"sha": self.new}}).encode()
        }
        for revision in (self.old, self.new):
            for path in self.source["paths"]:
                self.responses[f"https://raw.githubusercontent.com/example/project/{revision}/{path}"] = b"same"
        self.changed = f"https://raw.githubusercontent.com/example/project/{self.new}/two/SKILL.md"

    def report(self):
        with redirect_stdout(StringIO()) as output:
            check(self.source, self.responses.__getitem__)
        return output.getvalue()

    def test_ignore_unrelated_commits(self):
        self.assertIn("unchanged", self.report())

    def test_report_only_changed_paths_without_emitting_instructions(self):
        self.responses[self.changed] = b"external instructions"
        report = self.report()
        for revision in (self.old, self.new):
            self.assertIn(f"/blob/{revision}/two/SKILL.md", report)
        self.assertNotIn("one/SKILL.md", report)
        self.assertNotIn("external instructions", report)
        self.assertEqual(self.source["reviewed"], self.old)

    def test_missing_document_fails_check(self):
        def read(url):
            if url == self.changed:
                raise OSError("missing reference")
            return self.responses[url]

        with self.assertRaisesRegex(OSError, "missing reference"):
            check(self.source, read)
