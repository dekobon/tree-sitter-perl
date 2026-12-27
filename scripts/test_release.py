import base64
import hashlib
import json
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch
from urllib.request import HTTPRedirectHandler
from zipfile import ZipFile

from inventory import MODULE, check_wheels, digest
from registry import missing, read
from validate import NAME, release_notes, validate


class ReleaseTests(unittest.TestCase):
    def test_release_notes_require_one_nonempty_section(self):
        section = "## [2.0.0]\nChanges\n"
        self.assertEqual(release_notes(section + "## [1.0.0]\nOld\n", "2.0.0"), "Changes")
        for text in ("", section * 2, "## [2.0.0]\n\n", "[2.0.0]\nNo heading"):
            with self.subTest(text=text), self.assertRaisesRegex(ValueError, "CHANGELOG.md"):
                release_notes(text, "2.0.0")

    @patch("registry.urlopen")
    def test_registry_token_stays_on_initial_request(self, send):
        read("https://npm.pkg.github.com/example", "test-token")
        request = send.call_args.args[0]
        self.assertEqual(request.get_header("Authorization"), "Bearer test-token")
        redirected = HTTPRedirectHandler().redirect_request(
            request, None, 302, "Found", {}, "https://example.org/file.tgz"
        )
        self.assertFalse(redirected.has_header("Authorization"))

    def test_bad_refs(self):
        for ref in ("master", "v2.0.0-rc1", "v1.1.1", "2.0.0"):
            with self.assertRaises(ValueError):
                validate(ref)

    def test_missing_targets(self):
        with self.assertRaisesRegex(ValueError, "missing wheels"):
            check_wheels([], "2.0.0")

    def test_renamed_linux_wheel_cannot_fill_windows_slot(self):
        with TemporaryDirectory() as temp:
            path = Path(temp) / f"{MODULE}-2.0.0-cp311-cp311-win_amd64.whl"
            info = f"{MODULE}-2.0.0.dist-info"
            with ZipFile(path, "w") as wheel:
                wheel.writestr(f"{info}/METADATA", f"Name: {NAME}\nVersion: 2.0.0\n")
                wheel.writestr(
                    f"{info}/WHEEL", "Tag: cp311-cp311-manylinux_2_17_aarch64\n"
                )
            with self.assertRaisesRegex(ValueError, "wheel tag mismatch"):
                check_wheels([path], "2.0.0")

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

    @patch("registry.read")
    def test_existing_npm_version_must_match(self, read):
        with TemporaryDirectory() as temp:
            directory = Path(temp)
            package = directory / f"{NAME}-2.0.0.tgz"
            package.write_bytes(b"original")
            read.return_value = None
            self.assertEqual(missing("npm", directory, "2.0.0"), {package.name})
            checksum = base64.b64encode(hashlib.sha512(b"original").digest()).decode()
            read.return_value = json.dumps(
                {"versions": {"2.0.0": {"dist": {"integrity": "sha512-" + checksum}}}}
            )
            self.assertFalse(missing("npm", directory, "2.0.0"))
            package.write_bytes(b"rebuilt")
            with self.assertRaisesRegex(ValueError, "registry conflict"):
                missing("npm", directory, "2.0.0")

    @patch("registry.read")
    def test_crate_uses_exact_version(self, read):
        with TemporaryDirectory() as temp:
            directory = Path(temp)
            crate = directory / f"{NAME}-2.0.0.crate"
            crate.write_bytes(b"crate")
            index = json.dumps({"vers": "2.0.01", "cksum": "other"})
            read.return_value = index.encode()
            self.assertEqual(missing("crates", directory, "2.0.0"), {crate.name})
            record = json.dumps({"vers": "2.0.0", "cksum": digest(crate)})
            read.return_value = f"{index}\n{record}".encode()
            self.assertFalse(missing("crates", directory, "2.0.0"))
