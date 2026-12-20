"""All test songs, maps and profiles live in an isolated temporary library."""

from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "studio"))
import install_charts as charts


class InstallCharts(unittest.TestCase):
    def setUp(self):
        case = TemporaryDirectory(prefix="riff-map-tests-")
        self.addCleanup(case.cleanup)
        self.root = Path(case.name)
        self.src = self.root / "mapas novos"
        self.old = self.root / "baseline"
        self.dst = self.root / "jogavel"
        self.names = ["Ensaio", "Noite de Rock", "Fora"]
        self.args = ["--source", str(self.src), "--baseline", str(self.old), "--library", str(self.dst)]
        self.incoming = b"[[10,0,25],[10,1,0],[35,0,0,1],[70,1,0,2]]"
        for folder in self.src, self.old, self.dst:
            for song in self.names:
                base = folder / song
                base.mkdir(parents=True)
                for level in charts.LEVELS:
                    data = self.incoming if folder == self.src else b"[[0,0,0]]"
                    (base / f"{level}.json").write_bytes(data)
            (folder / "perfil.json").write_bytes(folder.name.encode())
            for name in ("faixa.json", "capa.png", "musica.flac", "guitarra.flac", "custom.json"):
                (folder / self.names[0] / name).write_bytes(folder.name.encode())

    def invoke(self, *args, expected=0):
        out, err = StringIO(), StringIO()
        with redirect_stdout(out), redirect_stderr(err):
            result = charts.main(self.args + list(args))
        self.assertEqual(result, expected, out.getvalue() + err.getvalue())
        return out.getvalue() + err.getvalue()

    def snapshot(self, root):
        return {path.relative_to(root): path.read_bytes() for path in root.rglob("*") if path.is_file()}

    def test_default_dry_run_and_reapplication_are_read_only(self):
        before = self.snapshot(self.root)
        with patch.object(charts, "stage_file", side_effect=AssertionError("tentou gravar")):
            self.assertIn("5 de 5", self.invoke("Ensaio"))
        self.assertEqual(before, self.snapshot(self.root))
        self.invoke("Ensaio", "--apply")
        # Even formatting in an already installed map must survive a second run.
        target = self.dst / "Ensaio" / "medio.json"
        target.write_bytes(b" \n" + self.incoming)
        installed = self.snapshot(self.root)
        with patch.object(charts, "stage_file", side_effect=AssertionError("regravou arquivo")):
            self.assertIn("0 de 5", self.invoke("--apply", "Ensaio"))
        self.assertEqual(installed, self.snapshot(self.root))

    def test_whitespace_multisong_and_excluded_files(self):
        (self.dst / "Ensaio" / "facil.json").write_bytes(b"[\n [ 0, 0, 0 ]\n]\n")
        expected = self.snapshot(self.root)
        for name in self.names[:2]:
            for level in charts.LEVELS:
                key = (self.dst / name / f"{level}.json").relative_to(self.root)
                expected[key] = self.incoming
        self.assertIn("10 de 10", self.invoke("--apply", *self.names[:2]))
        # Includes metadata, audio, cover, profile, extra chart and unselected song.
        self.assertEqual(expected, self.snapshot(self.root))

    def test_late_custom_edit_cancels_entire_batch(self):
        last = self.dst / "Noite de Rock" / "insano.json"
        last.write_bytes(b"[[50,1,0]]")
        before = self.snapshot(self.root)
        with patch.object(charts, "stage_file", side_effect=AssertionError("lote parcialmente gravado")):
            report = self.invoke("--apply", *self.names[:2], expected=1)
        self.assertIn(str(last), report)
        self.assertEqual(before, self.snapshot(self.root))

    def test_missing_or_invalid_file_in_any_tree(self):
        for folder in (self.old, self.src, self.dst):
            with self.subTest(folder=folder):
                target = folder / "Ensaio" / "insano.json"
                original = target.read_bytes()
                target.unlink()
                self.assertIn(str(target), self.invoke("--apply", "Ensaio", expected=1))
                target.write_bytes(b"not-json")
                self.assertIn(str(target), self.invoke("--apply", "Ensaio", expected=1))
                target.write_bytes(original)

    def test_invalid_notes_block_install(self):
        path = self.src / "Ensaio" / "facil.json"
        before = self.snapshot(self.dst)
        for rows in [
            [], {}, [None], [[1, 2]], [[False, 1, 0]], [[2, 1.0, 0]], [[10, 0, -1]],
            [[0, 3, 0]], [[0, -1, 0]], [[900000, 0, 0]], [[899999, 0, 3]],
            [[3, 0, 0, 0]], [[3, 0, 0, 3]], [[3, 0, 0, 1, 2]], [[-1, 0, 0]],
            [[2, 0, 0], [1, 1, 0]], [[2, 0, 0], [2, 0, 0]], [[1, 1, 20], [20, 1, 0]],
        ]:
            with self.subTest(rows=rows):
                path.write_text(json.dumps(rows), encoding="utf-8")
                self.assertIn(str(path), self.invoke("--apply", "Ensaio", expected=1))
        self.assertEqual(before, self.snapshot(self.dst))

    def test_escape_alias_and_duplicates(self):
        before = self.snapshot(self.root)
        for name in ("..", ".", "", "../Ensaio", r"..\Ensaio", "Ensaio.", "Ensaio ",
                     "D:/Ensaio", "Ensaio:stream", "/Ensaio", "A/B", "CON", r"\\server\song"):
            with self.subTest(name=name):
                self.invoke("--apply", name, expected=1)
        self.invoke("--apply", "Ensaio", "ENSAIO", expected=1)
        self.args[-1] = str(self.old)
        self.invoke("--apply", "Ensaio", expected=1)
        self.assertEqual(before, self.snapshot(self.root))

    def test_directory_link_or_windows_junction(self):
        target = self.dst / "Ensaio"
        real = self.root / "outside"
        target.rename(real)
        if os.name == "nt":
            import _winapi
            _winapi.CreateJunction(str(real), str(target))
            self.addCleanup(target.rmdir)
        else:
            target.symlink_to(real, target_is_directory=True)
        before = self.snapshot(real)
        self.assertIn("Link", self.invoke("--apply", "Ensaio", expected=1))
        self.assertEqual(before, self.snapshot(real))

    def test_root_ancestor_link(self):
        real = self.root / "library-tree"
        real.mkdir()
        self.dst.rename(real / "songs")
        alias = self.root / "redirected"
        if os.name == "nt":
            import _winapi
            _winapi.CreateJunction(str(real), str(alias))
            self.addCleanup(alias.rmdir)
        else:
            alias.symlink_to(real, target_is_directory=True)
        self.args[-1] = str(alias / "songs")
        before = self.snapshot(real)
        self.assertIn("Link", self.invoke("--apply", "Ensaio", expected=1))
        self.assertEqual(before, self.snapshot(real))

    def test_changed_after_planning_preserves_local_file(self):
        todo = charts.plan(self.src, self.old, self.dst, ["Ensaio"])
        todo[-1].target.write_bytes(b"[[42,1,0]]")
        before = self.snapshot(self.root)
        with self.assertRaises(charts.ChartError):
            charts.apply(todo)
        self.assertEqual(before, self.snapshot(self.root))

    def test_rollback_on_second_replace(self):
        replace = os.replace
        before = self.snapshot(self.root)
        attempts = 0

        def locked_once(source, destination):
            nonlocal attempts
            attempts += 1
            if attempts == 2:
                raise PermissionError("arquivo aberto")
            return replace(source, destination)

        with patch.object(charts.os, "replace", side_effect=locked_once):
            self.assertIn("arquivo aberto", self.invoke("--apply", "Ensaio", expected=1))
        self.assertEqual(attempts, 3)
        self.assertEqual(before, self.snapshot(self.root))


if __name__ == "__main__":
    unittest.main()
