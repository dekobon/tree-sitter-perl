import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from inventory import MODULE, check_wheels, digest
from registry import missing
from validate import validate


class ReleaseTests(unittest.TestCase):
    def test_bad_refs(self):
        for ref in ("master", "v2.0.0-rc1", "v1.1.1", "2.0.0"):
            with self.assertRaises(ValueError):
                validate(ref)

    def test_missing_targets(self):
        with self.assertRaisesRegex(ValueError, "missing wheels"):
            check_wheels([], "2.0.0")

    @patch("registry.read")
    def test_resume_partial_pypi(self, read):
        with TemporaryDirectory() as temp:
            directory = Path(temp)
            source = directory / f"{MODULE}-2.0.0.tar.gz"
            source.write_bytes(b"source")
            wheel = directory / "example.whl"
            wheel.write_bytes(b"wheel")
            entries = [{"filename": source.name, "digests": {"sha256": digest(source)}}]
            read.return_value = json.dumps({"urls": entries})
            self.assertEqual(missing("pypi", directory, "2.0.0"), {wheel.name})
            entries.append(
                {"filename": wheel.name, "digests": {"sha256": digest(wheel)}}
            )
            read.return_value = json.dumps({"urls": entries})
            self.assertFalse(missing("pypi", directory, "2.0.0"))
            wheel.write_bytes(b"different build")
            with self.assertRaisesRegex(ValueError, "registry conflict"):
                missing("pypi", directory, "2.0.0")

    @patch("registry.read", side_effect=TimeoutError)
    def test_outage_is_not_absence(self, read):
        with self.assertRaises(TimeoutError):
            missing("npm", Path("bundle"), "2.0.0")
