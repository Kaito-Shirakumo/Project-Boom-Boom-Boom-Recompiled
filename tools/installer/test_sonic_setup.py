"""Run with python tools/installer/test_sonic_setup.py."""
import hashlib
from pathlib import Path
import tempfile
import shutil
import uuid
import unittest

from sonic_setup import validate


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


if __name__ == "__main__":
    unittest.main()
