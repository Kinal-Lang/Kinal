"""Release promotion must use the six tested SDKs from the requested commit."""
import json
import os
import re
from pathlib import Path
import tempfile
import unittest
import zipfile
from unittest.mock import patch

from infra.scripts import selfhost_release as release


class SeedTests(unittest.TestCase):
    def test_linux_binary_and_legacy_launcher(self):
        elf = b"\x7fELF\x02\x01" + bytes(12) + b"\x3e\x00" + bytes(44)
        wrapper = b"#!/usr/bin/env sh\n"
        for files, error in (
            ({"kinal": elf}, None),
            ({"kinal": wrapper, "kinal.bin": elf}, None),
            ({"kinal": wrapper}, "Missing bootstrap compiler binary"),
            ({"kinal": bytes(64), "kinal.bin": elf}, "Unexpected executable architecture"),
        ):
            with self.subTest(files=list(files), error=error), tempfile.TemporaryDirectory() as temp:
                root = Path(temp)
                name = "Kinal-1.0.0-linux-x64"
                archive = root / (name + ".zip")
                with zipfile.ZipFile(archive, "w") as output:
                    for key, data in files.items():
                        output.writestr(name + "/" + key, data)
                (root / "SHA256SUMS-linux-x64.txt").write_text(
                    f"{release.sha256_file(archive)}  {archive.name}\n", encoding="utf-8")
                args = root, "v1.0.0", "linux-x64", root / "stage0"
                with patch.object(release, "exe_name", return_value="kinal"):
                    if error:
                        with self.assertRaisesRegex(SystemExit, error):
                            release.extract_seed(*args)
                        self.assertFalse(args[-1].exists())
                    else:
                        release.extract_seed(*args)
                        self.assertEqual((args[-1] / "kinal").read_bytes(), files["kinal"])


class DocumentationTests(unittest.TestCase):
    def test_sdk_links_resolve_offline_or_point_to_tagged_sources(self):
        with tempfile.TemporaryDirectory() as temp:
            sdk = Path(temp)
            (sdk / "LICENSE.txt").touch()
            version = release.read_version()
            release.stage_documentation(sdk, version)
            for guide in ("dev/build.md", "dev/zh-CN/build.md", "README.md", "README.zh-CN.md"):
                self.assertTrue((sdk / guide).is_file(), guide)
            tag = f"https://github.com/Kinal-Lang/Kinal/blob/v{version}/"
            for page in sdk.rglob("*.md"):
                text = page.read_text(encoding="utf-8")
                text = re.sub(r"^```.*?^```\s*$", "", text, flags=re.MULTILINE | re.DOTALL)
                text = re.sub(r"`[^`\n]+`", "", text)
                for link in re.findall(r"\]\(([^) \n]+)", text):
                    path = link.partition("#")[0]
                    if path.startswith(tag):
                        self.assertTrue((release.ROOT / path[len(tag):]).is_file(), (page, link))
                    elif path and not re.match(r"\w+:|/", path):
                        target = (page.parent / path).resolve()
                        self.assertTrue(target.is_relative_to(sdk.resolve()) and target.exists(), (page, link))


class ReleasePromotionTests(unittest.TestCase):
    def test_only_successful_trusted_run_on_exact_commit_is_accepted(self):
        with tempfile.TemporaryDirectory() as temp:
            output = Path(temp) / "output"
            env = {"GITHUB_SHA": "abc", "BRANCH": "main", "GITHUB_REPOSITORY": "org/project",
                   "GITHUB_REF_TYPE": "branch", "RUN_ID": "17", "GITHUB_OUTPUT": str(output)}
            run = {"id": 17, "head_sha": "abc", "head_branch": "main", "workflow_id": 3,
                   "head_repository": {"full_name": "org/project"}, "conclusion": "success", "event": "push"}
            jobs = [{"name": host, "conclusion": "success"} for host in release.HOSTS]

            def api(command):
                data = {"actions/workflows/ci.yml": {"id": 3}, "actions/runs/17": run,
                        "actions/runs/17/jobs?per_page=100": {"jobs": jobs}}
                return json.dumps(data[command[-1].split("org/project/")[1]]).encode()

            with patch.dict(os.environ, env), patch.object(release.subprocess, "check_output", side_effect=api):
                release.resolve_run()
                self.assertIn("run_id=17", output.read_text())
                for key, value in (("head_sha", "older"), ("event", "pull_request"), ("workflow_id", 4),
                                   ("head_branch", "other"), ("head_repository", {"full_name": "fork/project"})):
                    with self.subTest(key=key), patch.dict(run, {key: value}), self.assertRaises(SystemExit):
                        release.resolve_run()
                jobs[-1]["conclusion"] = "skipped"
                with self.assertRaises(SystemExit):
                    release.resolve_run()

    def test_every_archive_digest_matches_its_bytes_before_promotion(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for host in release.HOSTS:
                lines = []
                for ext in (("zip",) if host.startswith("win-") else ("zip", "tar.gz", "tar.xz")):
                    path = root / f"Kinal-{release.read_version()}-{host}.{ext}"
                    path.write_bytes(host.encode())
                    lines.append(f"{release.sha256_file(path)}  {path.name}")
                (root / f"SHA256SUMS-{host}.txt").write_text("\n".join(lines))
            release.verify_assets(root)
            self.assertEqual(14, len((root / "SHA256SUMS.txt").read_text().splitlines()))
            (root / "SHA256SUMS.txt").unlink()
            path.write_bytes(b"wrong archive")
            with self.assertRaisesRegex(SystemExit, "Checksum mismatch"):
                release.verify_assets(root)
