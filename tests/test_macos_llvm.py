"""Exercise the Intel Homebrew download boundary without running brew."""
import hashlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from infra.scripts.install_macos_llvm import fetch


class IntelBottles(unittest.TestCase):
    def test_fetch_pins_blob_and_uses_the_brew_filename(self):
        data = b"verified archive"
        digest = hashlib.sha256(data).hexdigest()
        with tempfile.TemporaryDirectory() as directory, patch(
            "urllib.request.urlopen",
            side_effect=[io.BytesIO(b'{"token": "read-only"}'), io.BytesIO(data)],
        ) as open_url:
            archive = fetch(Path(directory), "llvm", "21.1.8", digest)
            self.assertEqual(archive.name, "llvm@21--21.1.8.sonoma.bottle.tar.gz")
            self.assertEqual(archive.read_bytes(), data)
            blob = open_url.call_args.args[0]
            self.assertEqual(blob.full_url, f"https://ghcr.io/v2/homebrew/core/llvm/21/blobs/sha256:{digest}")
            self.assertNotIn("Authorization", blob.headers)

    def test_checksum_mismatch_prevents_installation(self):
        with tempfile.TemporaryDirectory() as directory, patch(
            "urllib.request.urlopen",
            side_effect=[io.BytesIO(b'{"token": "read-only"}'), io.BytesIO(b"unexpected")],
        ):
            with self.assertRaisesRegex(SystemExit, "checksum mismatch"):
                fetch(Path(directory), "lld", "21.1.8_1", "0" * 64)
