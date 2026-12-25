"""Run with python tools/installer/test_sonic_setup.py."""
import contextlib
import hashlib
import io
import json
import os
from pathlib import Path
import tempfile
import shutil
import uuid
import unittest

from sonic_setup import EXE, install, prepare, validate


class LoadiineTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(tempfile.gettempdir()) / ("sonic-test-" + uuid.uuid4().hex)
        self.root.mkdir()
        self.addCleanup(shutil.rmtree, self.root)
        for folder in ("code", "content", "meta"):
            (self.root / folder).mkdir()
        (self.root / "content/file").touch()
        (self.root / "code/main.rpx").write_bytes(b"fixture")
        self.digest = hashlib.sha256(b"fixture").hexdigest()
        self.metadata("0005000010177800")

    def metadata(self, tid, version="16"):
        tag = "" if version is None else f'<title_version type="unsignedInt">{version}</title_version>'
        (self.root / "meta/meta.xml").write_text(f"<menu><title_id>{tid}</title_id>{tag}</menu>")

    def test_update_required(self):
        for version in (None, "", "0", "15", "-1", "16x"):
            with self.subTest(version=version):
                self.metadata("0005000010177800", version)
                with self.assertRaisesRegex(ValueError, "v1[.]1[.]0.*title_version 16"):
                    validate(self.root, self.digest)

    def test_supported_regions(self):
        for tid in ("0005000010177800", "0005000010177900", "0005000010175900"):
            self.metadata(tid, "17")
            (self.root / "code/app.xml").write_text(f"<app><title_id>0005000e{tid[8:]}</title_id></app>")
            self.assertEqual(validate(self.root, self.digest)[1], tid)
        self.metadata("0005000010177800")
        with self.assertRaisesRegex(ValueError, "do not match"):
            validate(self.root, self.digest)

    def test_loadiine_paths(self):
        tid = "0005000010177800"
        for path in (self.root, self.root / "code", self.root / "code/main.rpx"):
            self.assertEqual(validate(path, self.digest), (self.root.resolve(), tid))

    def test_merged_update(self):
        launcher = self.root / "code/WiiULauncher.rpx"
        (self.root / "code/main.rpx").rename(launcher)
        (self.root / "code/app.xml").write_text("<app><title_id>0005000e10177800</title_id></app>")
        self.assertEqual(validate(launcher, self.digest)[1], "0005000010177800")

    def test_legacy_name(self):
        (self.root / "code/main.rpx").rename(self.root / "code/cking.rpx")
        with self.assertRaises(ValueError):
            validate(self.root, self.digest)

    def test_wrong_game(self):
        self.metadata("0005000010143500")
        with self.assertRaises(ValueError):
            validate(self.root, self.digest)

    def test_inconsistent_metadata(self):
        (self.root / "code/app.xml").write_text("<app><title_id>00050000101F6000</title_id></app>")
        with self.assertRaises(ValueError):
            validate(self.root, self.digest)

    def test_wrong_executable(self):
        with self.assertRaises(ValueError):
            validate(self.root, "0" * 64)

    def test_incomplete(self):
        for name in ("code/main.rpx", "meta", "content"):
            part = self.root / name
            hidden = part.rename(self.root / "hidden")
            with self.assertRaises(ValueError):
                validate(self.root, self.digest)
            hidden.rename(part)


@unittest.skipUnless(os.name == "nt", "the Sonic build is for Windows")
class PrepareTests(unittest.TestCase):
    metadata = LoadiineTests.metadata

    def setUp(self):
        LoadiineTests.setUp(self)
        self.pkg = self.root / "pkg"
        self.data = self.root / "data folder"
        for name, text in (("sdk/manifest.json", '{"version": "v1"}'), ("sdk/sonic/rpx.sha256", self.digest),
                           ("sdk/sonic/" + EXE, "runtime"), ("sdk/sonic/runtime/assets/sci/language.txt", "en")):
            (self.pkg / name).parent.mkdir(parents=True, exist_ok=True)
            (self.pkg / name).write_text(text)

    def run_prepare(self):
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = prepare(self.pkg, self.data, str(self.root))
        return code, out.getvalue().splitlines()

    def test_prepare(self):
        code, lines = self.run_prepare()
        self.assertEqual((code, lines[-1]), (0, "progress 1 Ready to play"))
        self.assertTrue(all(line.startswith("progress ") for line in lines))
        state = json.loads((self.data / "install.json").read_text())
        self.assertEqual(state, dict(version="v1", exe=EXE, game_dir=str(self.root.resolve()), title_id="0005000010177800"))
        self.assertEqual((self.data / EXE).read_text(), "runtime")
        self.assertEqual(self.run_prepare()[1][-1], "progress 1 Already set up")
        # same version number, another runtime: a new release
        (self.pkg / "sdk/sonic" / EXE).write_text("newer runtime")
        self.assertEqual(self.run_prepare()[1][-1], "progress 1 Ready to play")
        self.assertEqual((self.data / EXE).read_text(), "newer runtime")

    def test_matches_wizard_install(self):
        install(self.pkg / "sdk/sonic", self.data, self.root.resolve(), "0005000010177800", "v1")
        self.assertEqual(self.run_prepare()[1][-1], "progress 1 Already set up")

    def test_wrong_input(self):
        self.metadata("0005000010177800", "0")
        code, lines = self.run_prepare()
        self.assertEqual(code, 1)
        self.assertRegex(lines[-1], "^wrong-input game .*title_version 16")
        self.assertFalse(self.data.exists())

    def test_cancelled_run(self):
        stale = self.data / "bin" / (uuid.uuid4().hex + ".tmp")
        stale.parent.mkdir(parents=True)
        stale.write_text("partial")
        (self.data / "setup.lock").touch()
        self.assertEqual(self.run_prepare()[0], 0)
        self.assertFalse(stale.exists())

    def test_running_twice(self):
        import msvcrt
        self.data.mkdir()
        with open(self.data / "setup.lock", "wb") as lock:
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            self.assertEqual(self.run_prepare()[0], 1)


if __name__ == "__main__":
    unittest.main()
