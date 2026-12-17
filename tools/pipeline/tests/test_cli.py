import io
import json
import os
import shutil
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest import mock

import epic
import gates
import pipeline
import prsize
import runner

FIXTURES = Path(__file__).parent / "fixtures" / "cov"


class Cli(unittest.TestCase):
    def run_main(self, *argv, env=None):
        out = io.StringIO()
        with mock.patch.dict(os.environ, env or {}, clear=False), redirect_stdout(out):
            code = pipeline.main(list(argv))
        return code, out.getvalue()

    def test_pr_size_reports_and_fails_only_when_strict(self):
        over = prsize.judge([prsize.Count("src/a.cpp", "code", 10_000, 0)], pipeline.load_config(pipeline.repo_root())["pr_size"])
        with tempfile.TemporaryDirectory() as d, mock.patch.object(prsize, "measure", return_value=over) as measure:
            summary = Path(d, "summary.md")
            env = {"GITHUB_STEP_SUMMARY": str(summary), "GITHUB_ACTIONS": "true"}
            code, out = self.run_main("pr-size", "--base", "main", "--head", "worktree", env=env)
            self.assertEqual(code, 0)
            self.assertIsNone(measure.call_args.args[2])  # worktree means no head commit
            self.assertIn("::warning title=PR size::", out)
            self.assertIn("## PR size", summary.read_text())
            code, _ = self.run_main("pr-size", "--strict")
            self.assertEqual(code, 1)

    @unittest.skipUnless(shutil.which("doxygen"), "needs doxygen")
    def test_index_writes_json_and_markdown(self):
        with tempfile.TemporaryDirectory() as d:
            code, out = self.run_main("index", "--coverage", str(FIXTURES), "--out", d, env={"GITHUB_STEP_SUMMARY": ""})
            self.assertEqual(code, 0)
            self.assertIn("## Functions", out)
            data = json.loads(Path(d, "functions.json").read_text())
            self.assertEqual(data["version"], 1)
            self.assertTrue(Path(d, "functions.md").exists())

    def test_gate_uses_an_index_file_or_builds_one(self):
        passing = [gates.Result("x", gates.PASS, "ok")]
        failing = [gates.Result("x", gates.FAIL, "no")]
        with tempfile.TemporaryDirectory() as d, mock.patch.object(runner, "run_gates", return_value=failing) as run_gates, mock.patch.object(
            runner, "write_index", return_value=({"functions": []}, "")
        ) as write_index, mock.patch.object(runner, "read_task", return_value=None):
            index_file = Path(d, "functions.json")
            code, out = self.run_main("gate", "--index", str(index_file), env={"GITHUB_STEP_SUMMARY": ""})
            self.assertEqual(code, 1)
            self.assertEqual(run_gates.call_args.args[2], "default")
            self.assertIsNone(run_gates.call_args.args[4])
            write_index.assert_called_once()
            index_file.write_text('{"functions": [], "measured": true}')
            self.enterContext(mock.patch.object(runner, "branch_base", return_value="origin/main"))
            run_gates.return_value = passing
            code, out = self.run_main("gate", "--workflow", "write-tests", "--head", "abc", "--index", str(index_file), env={"GITHUB_STEP_SUMMARY": ""})
            self.assertEqual(code, 0)
            self.assertEqual(run_gates.call_args.args[2:5], ("write-tests", "origin/main", "abc"))
            self.assertIn("## Gates: write-tests", out)

    def test_the_base_is_the_recorded_one_unless_given(self):
        with mock.patch.object(runner, "check", return_value=("pass", "")) as check, mock.patch.object(runner, "branch_base", return_value="1-a"):
            self.run_main("check")
            self.assertEqual(check.call_args.args[3], "1-a")
            self.run_main("check", "--base", "main")
            self.assertEqual(check.call_args.args[3], "main")

    def test_branch(self):
        err = io.StringIO()
        with mock.patch.object(runner, "start_branch") as start, mock.patch("sys.stderr", err):
            code, out = self.run_main("branch", "2-b", "--base", "1-a")
            self.assertEqual((code, out, start.call_args.args[1:]), (0, "On branch 2-b, compared with 1-a\n", ("2-b", "1-a")))
            start.side_effect = ValueError("no such base")
            self.assertEqual(self.run_main("branch", "2-b", "--base", "x")[0], 1)
            self.assertIn("no such base", err.getvalue())

    def test_epic(self):
        err = io.StringIO()
        with mock.patch.object(epic, "GitHub") as hub, mock.patch("sys.stderr", err):
            with mock.patch.object(epic, "update", return_value={"phase": 1}):
                self.assertEqual(self.run_main("epic", "update", "1"), (0, '{\n  "phase": 1\n}\n'))
            with mock.patch.object(epic, "read", return_value=("state", "")), mock.patch.object(epic, "plan", return_value={}) as plan:
                self.assertEqual(self.run_main("epic", "status", "1"), (0, "{}\n"))
                self.assertEqual(plan.call_args.args[0], "state")
            with mock.patch.object(epic, "wait", side_effect=[True, False]) as wait:
                self.assertEqual(self.run_main("epic", "wait", "1", "--timeout", "2")[0], 0)
                self.assertEqual(wait.call_args.args[3], 7200)
                self.assertEqual(self.run_main("epic", "wait", "1")[0], 8)
            with mock.patch.object(epic, "reply") as reply, mock.patch("sys.stdin", io.StringIO("done")):
                self.assertEqual(self.run_main("epic", "reply", "30", "--handled", "R1", "C1")[0], 0)
                self.assertEqual(reply.call_args.args[1:], (30, "done", ["R1", "C1"]))
            with mock.patch.object(epic, "decide") as decide, mock.patch("sys.stdin", io.StringIO("use spans")):
                self.assertEqual(self.run_main("epic", "decide", "1")[0], 0)
                self.assertEqual(decide.call_args.args[1:], (1, "use spans"))
            hub.side_effect = RuntimeError("not logged in")
            self.assertEqual(self.run_main("epic", "status", "1")[0], 1)
            self.assertIn("not logged in", err.getvalue())

    def test_check_takes_the_workflow_from_the_task(self):
        with mock.patch.object(runner, "check", return_value=("fail", "report\n")) as check, mock.patch.object(
            runner, "read_task", return_value={"workflow": "fix-bug"}
        ):
            code, out = self.run_main("check")
            self.assertEqual((code, out, check.call_args.args[2]), (1, "report\n", "fix-bug"))
            check.return_value = ("ask", "")
            self.assertEqual(self.run_main("check")[0], 0)

    def test_task_commands(self):
        with mock.patch.object(runner, "write_task") as write, mock.patch.object(runner, "read_task", return_value=None), mock.patch.object(
            runner, "clear_task", return_value=False
        ):
            self.assertEqual(self.run_main("task", "start", "--workflow", "nope")[0], 1)
            code, out = self.run_main("task", "start", "--workflow", "fix-bug", "--issue", "7")
            self.assertEqual((code, out.strip()), (0, "Task started: workflow fix-bug, issue #7"))
            self.assertEqual(write.call_args.args[1]["workflow"], "fix-bug")
            self.assertIn("Task started: workflow document\n", self.run_main("task", "start", "--workflow", "document")[1])
            self.assertIn("No task", self.run_main("task", "show")[1])
            self.assertIn("No task", self.run_main("task", "clear")[1])
        with mock.patch.object(runner, "read_task", return_value={"workflow": "w"}), mock.patch.object(runner, "clear_task", return_value=True):
            self.assertIn('"workflow": "w"', self.run_main("task", "show")[1])
            self.assertIn("Task cleared.", self.run_main("task", "clear")[1])

    def test_hook_stop_reads_stdin_and_reports_on_stderr_when_blocking(self):
        err = io.StringIO()
        with mock.patch.object(runner, "stop_hook", return_value=(2, "fix it\n")) as hook, mock.patch("sys.stdin", io.StringIO('{"cwd": "/x"}')), mock.patch(
            "sys.stderr", err
        ):
            code, out = self.run_main("hook-stop")
        self.assertEqual((code, out, err.getvalue(), hook.call_args.args[0]), (2, "", "fix it\n", {"cwd": "/x"}))
        with mock.patch.object(runner, "stop_hook", return_value=(0, "")) as hook, mock.patch("sys.stdin", io.StringIO("")):
            self.assertEqual(self.run_main("hook-stop")[0], 0)
            self.assertEqual(hook.call_args.args[0], {})


if __name__ == "__main__":
    unittest.main()
