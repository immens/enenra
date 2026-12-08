"""DEC-132: the documentation check follows the repository's working-tree scope."""

from pathlib import Path
import runpy
import subprocess
import tempfile
import unittest


active_markdown_files = runpy.run_path(str(Path(__file__).resolve().parents[1] / "context-audit.py"))[
    "active_markdown_files"
]


class ContextAuditTest(unittest.TestCase):
    def test_scans_drafts_and_tracked_documents_but_skips_local_output(self):
        with tempfile.TemporaryDirectory() as directory:
            project = Path(directory)
            subprocess.run(["git", "init", "-q"], cwd=project, check=True)
            (project / ".gitignore").write_text(".scratch/\ncmake-build-*/\n", encoding="utf-8")
            for name in (
                ".scratch/tracked.md", ".scratch/note.md", "cmake-build-debug/README.md",
                "docs/archive/history.md", "docs/New guide.md", "Old.md",
            ):
                path = project / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.touch()
            subprocess.run(["git", "add", "-f", ".scratch/tracked.md", "Old.md"], cwd=project, check=True)
            (project / "Old.md").unlink()

            self.assertEqual(active_markdown_files(project), [
                project / ".scratch/tracked.md", project / "docs/New guide.md",
            ])
