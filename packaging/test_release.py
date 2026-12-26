"""Exercise the publication path with tiny local files and no GitHub writes."""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import release


class ReleaseTest(unittest.TestCase):
    commit = "ab" * 20
    version = f"v{release.VERSION}"
    beta = f"{version}-beta.1"

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        self.dist = root / "dist"
        self.dist.mkdir()
        self.notes = root / "docs" / "releases" / f"{self.beta}.md"
        self.notes.parent.mkdir(parents=True)
        self.notes.write_text("A new town awaits.")
        for name in release.DOWNLOADS:
            (self.dist / name).write_bytes(name.encode())
        (self.dist / "SHA256SUMS").write_text(release.checksums(self.dist))
        self.assets = [{"name": p.name, "digest": "sha256:" + release.record(p)["sha256"]}
                       for p in self.dist.iterdir()]
        env = patch.dict(os.environ, GITHUB_SHA=self.commit, GITHUB_EVENT_NAME="push",
                         GITHUB_REF=f"refs/tags/{self.beta}", GITHUB_REPOSITORY="owner/town",
                         GITHUB_RUN_NUMBER="7", GITHUB_RUN_ATTEMPT="2", clear=True)
        for mock in (env, patch.object(release, "ROOT", root), patch.object(release, "run"),
                     patch.object(subprocess, "run"), patch("release.print")):
            mock.start()
            self.addCleanup(mock.stop)
        release.run.side_effect = self.command
        self.created = self.published = None

    def command(self, *args):
        if args[:2] == ("git", "rev-parse") or args[-1] == ".sha":
            return self.commit
        if args[:2] == ("git", "log"):
            return "A town update"
        if args[:3] == ("gh", "api", "--paginate"):
            return ""
        if args[:3] == ("gh", "release", "create"):
            self.created = args
        elif args[:3] == ("gh", "release", "view"):
            return json.dumps({"isDraft": True, "databaseId": 1})
        elif args[:3] == ("gh", "release", "upload"):
            self.assertCountEqual(args[5:], self.dist.iterdir())
        elif args == ("gh", "api", "repos/owner/town/releases/1"):
            return json.dumps({"assets": self.assets})
        elif args[:4] == ("gh", "api", "-X", "PATCH"):
            self.published = args
        else:
            self.fail(f"Unexpected command: {args}")
        return "ok"

    def test_channels(self):
        for ref, tag, branch, stable in [
            ("refs/heads/staging", "staging-7-2-abababab", "staging", False),
            (f"refs/tags/{self.version}-rc.2", f"{self.version}-rc.2", "staging", False),
            (f"refs/tags/{self.beta}", self.beta, "main", False),
            (f"refs/tags/{self.version}", self.version, "main", True),
        ]:
            with self.subTest(ref=ref):
                os.environ["GITHUB_REF"] = ref
                if stable:
                    os.environ["STABLE_REVIEWED_SHA"] = self.commit
                release.publish(self.dist)
                subprocess.run.assert_called_once_with(
                    ["git", "merge-base", "--is-ancestor", self.commit, f"origin/{branch}"], check=True)
                subprocess.run.reset_mock()
                self.assertEqual(self.created[3], tag)
                self.assertIn("--draft", self.created)
                self.assertEqual("--verify-tag" in self.created, ref.startswith("refs/tags/"))
                self.assertEqual("--prerelease" in self.created, not stable)
                self.assertIn("draft=false", self.published)
                self.assertIn(f"make_latest={str(stable).lower()}", self.published)
                if tag == self.beta:
                    self.assertIn("SpongeBob: My Bikini Bottom · Beta 1", self.created)
                    notes = self.created[self.created.index("--notes") + 1]
                    self.assertIn(self.notes.read_text(), notes)
                    for asset in self.assets:
                        self.assertIn(f"/releases/download/{tag}/{asset['name']}", notes)
                self.created = self.published = None

    def test_reject_invalid_refs(self):
        for ref in ["refs/heads/main", "refs/tags/v99.99.99-beta.1",
                    *(f"refs/tags/{self.version}-{s}" for s in
                      ("beta", "beta.0", "beta.01", "beta.1.2", "beta.-1", "rc.0", "Beta.1"))]:
            with self.subTest(ref=ref), self.assertRaises(SystemExit):
                release.release_target(ref, self.commit)

    def test_beta_off_main(self):
        subprocess.run.side_effect = subprocess.CalledProcessError(1, "git merge-base")
        with self.assertRaises(subprocess.CalledProcessError):
            release.publish(self.dist)
        self.assertIsNone(self.created)

    def test_missing_notes(self):
        self.notes.unlink()
        with self.assertRaisesRegex(SystemExit, "notes"):
            release.publish(self.dist)
        self.assertIsNone(self.created)

    def test_stable_still_requires_reviews(self):
        os.environ["GITHUB_REF"] = f"refs/tags/{self.version}"
        with self.assertRaisesRegex(SystemExit, "desktop and save reviews"):
            release.publish(self.dist)
        self.assertIsNone(self.created)

    def test_incomplete_upload_stays_private(self):
        self.assets.pop()
        with self.assertRaisesRegex(SystemExit, "Draft upload"):
            release.publish(self.dist)
        self.assertIsNone(self.published)


if __name__ == "__main__":
    unittest.main()
