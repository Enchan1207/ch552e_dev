import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("ci_examples", Path(__file__).resolve().parents[1] / "tools/ci_examples.py")
ci_examples = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ci_examples)


class ExampleSelectionTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.examples = ["echo", "uart"]
        for name in self.examples:
            path = self.root / "examples" / name / "CMakeLists.txt"
            path.parent.mkdir(parents=True)
            path.touch()

    def select(self, *paths):
        return ci_examples.select_examples(self.root, list(paths))

    def test_example_only_and_multiple_changes(self):
        self.assertEqual(self.select("examples/uart/main.c", "examples/uart/usb_cdc.c"), ["uart"])
        self.assertEqual(self.select("examples/echo/main.c", "examples/uart/main.c"), self.examples)

    def test_common_changes_select_all(self):
        for path in ["src/hardware/uart1/isr.c", "include/hardware/uart1.h", "cmake/toolchain.cmake",
                     "CMakeLists.txt", "CMakePresets.json", "examples/CMakeLists.txt",
                     ".github/workflows/build.yml", "tools/ci_examples.py", "tests/test_ci_examples.py",
                     "examples/common/util.c"]:
            with self.subTest(path=path):
                self.assertEqual(self.select(path), self.examples)

    def test_docs_tests_and_no_changes_select_none(self):
        for paths in [[], ["README.md", "docs/usb-cdc.md"], ["tests/uart1_test.cpp"], ["tools/cdc_smoke.py"]]:
            self.assertEqual(ci_examples.select_examples(self.root, paths), [])

    def test_new_example_is_discovered_without_workflow_change(self):
        path = self.root / "examples" / "new_example" / "CMakeLists.txt"
        path.parent.mkdir()
        path.touch()
        self.assertEqual(self.select("examples/new_example/main.c"), ["new_example"])
        self.assertEqual(self.select("src/new.c"), ["echo", "new_example", "uart"])

    def test_removed_example_and_manual_run(self):
        self.assertEqual(self.select("examples/deleted/main.c"), self.examples)
        self.assertEqual(ci_examples.select_examples(self.root, None), self.examples)


class GitComparisonTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.git("init", "-q")
        self.git("config", "user.name", "CI test")
        self.git("config", "user.email", "ci@example.invalid")
        self.base = self.commit("base.txt")

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=self.root, text=True).strip()

    def commit(self, path):
        target = self.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_text(path)
        self.git("add", ".")
        self.git("commit", "-qm", path)
        return self.git("rev-parse", "HEAD")

    def test_pr_diff_excludes_new_base_branch_changes(self):
        head = self.commit("examples/uart/main.c")
        self.git("checkout", "-q", "--detach", self.base)
        base = self.commit("src/new-base.c")
        event = {"pull_request": {"base": {"sha": base}, "head": {"sha": head}}}
        self.assertEqual(ci_examples.changed_files(self.root, "pull_request", event), ["examples/uart/main.c"])

    def test_push_includes_all_commits_and_both_sides_of_rename(self):
        before = self.commit("src/shared.c")
        self.commit("examples/uart/main.c")
        self.git("mv", "src/shared.c", "examples/uart/moved.c")
        self.git("commit", "-qm", "move")
        event = {"before": before, "after": self.git("rev-parse", "HEAD")}
        paths = ci_examples.changed_files(self.root, "push", event)
        self.assertEqual(set(paths), {"src/shared.c", "examples/uart/main.c", "examples/uart/moved.c"})

    def test_initial_push_manual_and_missing_history_build_all(self):
        self.assertIsNone(ci_examples.changed_files(self.root, "push", {"before": "0" * 40, "after": self.base}))
        self.assertIsNone(ci_examples.changed_files(self.root, "workflow_dispatch", {}))
        self.assertIsNone(ci_examples.changed_files(self.root, "push", {"before": "1" * 40, "after": self.base}))

    def test_invalid_sha_fails(self):
        with self.assertRaises(ValueError):
            ci_examples.changed_files(self.root, "push", {"before": "--bad-ref", "after": self.base})


if __name__ == "__main__":
    unittest.main()
