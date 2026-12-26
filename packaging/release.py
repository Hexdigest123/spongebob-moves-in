"""Pair tested artifacts, then publish exactly those bytes through a GitHub draft."""
import argparse
import json
import os
import re
import shutil
import subprocess
import zipfile
from pathlib import Path

from package import ROOT, VERSION, record

BASE = f"BikiniBottom-{VERSION}"
SETUP = f"{BASE}-win-x64-Setup.exe"
PLAY = f"{BASE}-win-x64-Play.zip"
LINUX = "BikiniBottom-linux-x86_64.AppImage"
SOURCE = f"{BASE}-Source.zip"
DOWNLOADS = [SETUP, LINUX, PLAY, SOURCE]


def checksums(root):
    return "".join(f"{record(root / name)['sha256']}  {name}\n" for name in DOWNLOADS)


def assemble(inputs, dist, commit):
    paths = [inputs / "installer" / SETUP, inputs / "build-linux" / LINUX,
             inputs / "installer" / PLAY, inputs / "source" / SOURCE]
    for path in paths:
        if not path.is_file() or not path.stat().st_size:
            raise SystemExit(f"Missing download: {path}")
    linux = json.loads((inputs / "build-linux/linux.json").read_text())
    with zipfile.ZipFile(inputs / "installer" / PLAY) as z:
        windows = json.loads(z.read("manifest.json"))
    for system, manifest in [("linux", linux), ("windows", windows)]:
        if (manifest["version"], manifest["commit"], manifest["platform"]) != (VERSION, commit, system):
            raise SystemExit(f"Wrong version, commit or platform for {system}")
    def media(manifest):
        return {k: v for k, v in manifest["files"].items() if k.startswith("assets/")}
    if not media(linux) or media(linux) != media(windows):
        raise SystemExit("Windows and Linux media do not match")
    dist.mkdir(exist_ok=False)
    for path in paths:
        shutil.copyfile(path, dist / path.name)
    (dist / "SHA256SUMS").write_text(checksums(dist))
    print(f"{len(media(linux))} matching assets on both platforms")
    print(checksums(dist))


def run(*cmd):
    return subprocess.check_output(cmd, text=True).strip()


def release_target(ref, commit):
    if ref == "refs/heads/staging":
        tag = f"staging-{os.environ['GITHUB_RUN_NUMBER']}-{os.environ['GITHUB_RUN_ATTEMPT']}-{commit[:8]}"
        return tag, "staging"
    match = re.fullmatch(rf"refs/tags/v{re.escape(VERSION)}(?:-(beta|rc)\.[1-9][0-9]*)?", ref)
    if not match:
        raise SystemExit("Tag must match the CMake version")
    return ref.removeprefix("refs/tags/"), match[1] or "stable"


def publish(dist):
    ref, commit = os.environ["GITHUB_REF"], os.environ["GITHUB_SHA"]
    if os.environ["GITHUB_EVENT_NAME"] != "push" or run("git", "rev-parse", "HEAD") != commit:
        raise SystemExit("Expected the selected push revision")
    if (dist / "SHA256SUMS").read_text() != checksums(dist):
        raise SystemExit("Download checksum mismatch")
    tag, channel = release_target(ref, commit)
    preview = channel == "staging"
    stable = channel == "stable"
    branch = "main" if channel in ("stable", "beta") else "staging"
    subprocess.run(["git", "merge-base", "--is-ancestor", commit, f"origin/{branch}"], check=True)
    if stable and os.environ.get("STABLE_REVIEWED_SHA") != commit:
        raise SystemExit("The desktop and save reviews must approve this exact revision")
    if preview and run("git", "rev-parse", "origin/staging") != commit:
        raise SystemExit("A newer preview has superseded this one")

    repo = os.environ["GITHUB_REPOSITORY"]
    url = f"https://github.com/{repo}/releases/download/{tag}"
    if channel == "beta":
        title = f"SpongeBob: My Bikini Bottom · Beta {tag.rsplit('.', 1)[1]}"
        path = ROOT / "docs" / "releases" / f"{tag}.md"
        summary = path.read_text(encoding="utf-8").strip() if path.is_file() else ""
        if not summary:
            raise SystemExit(f"Missing beta release notes: docs/releases/{tag}.md")
    else:
        title = f"My Bikini Bottom · {tag}"
        summary = run("git", "log", "-1", "--format=%s")

    def link(label, name):
        size = (dist / name).stat().st_size / 2**20
        return f"[{label} ({size:.1f} MiB)]({url}/{name})"
    notes = f"""**{link("Windows x64 installer", SETUP)} · {link("Linux x86_64 AppImage", LINUX)}**

{summary}

### Install or update

- **Windows:** Open Setup and follow the wizard. You can choose a different folder or add a desktop shortcut. The installer and game are unsigned.
- **Linux:** Run `chmod +x {LINUX}` and `./{LINUX}`. Without FUSE use `./{LINUX} --appimage-extract-and-run`.

All game content is included. To update, close the game and run the new Setup again or replace the AppImage. Setup backs up your towns and settings in `%LOCALAPPDATA%\\bikini-bottom\\Backups`. On Linux, back up `$XDG_DATA_HOME/bikini-bottom` (default `~/.local/share/bikini-bottom`) before upgrading.

{link("Portable Windows ZIP", PLAY)} · {link("Source ZIP with assets", SOURCE)} · [SHA-256 checksums]({url}/SHA256SUMS)

Game {VERSION} · `{commit}`"""
    args = ["gh", "release", "create", tag, "--draft", "--target", commit,
            "--title", title, "--notes", notes]
    if not preview:
        args.append("--verify-tag")
    if not stable:
        args.append("--prerelease")
    names = DOWNLOADS + ["SHA256SUMS"]
    # A tag retry may resume our own incomplete draft. Never replace a
    # published release, or pick an arbitrary draft if there are duplicates.
    matches = run("gh", "api", "--paginate", f"repos/{repo}/releases?per_page=100",
                  "--jq", f'.[] | select(.tag_name == "{tag}") | .id').splitlines()
    if len(matches) > 1:
        raise SystemExit("Multiple drafts for the same tag; resolve them before retrying")
    if matches:
        previous = json.loads(run("gh", "api", f"repos/{repo}/releases/{matches[0]}"))
        if (not previous["draft"] or previous["body"] != notes or previous["name"] != title
                or previous["target_commitish"] != commit or previous["prerelease"] != (not stable)):
            raise SystemExit("This release already exists or belongs to another build")
    else:
        print(run(*args))
    release = json.loads(run("gh", "release", "view", tag, "--json", "databaseId,isDraft"))
    if not release["isDraft"] or (matches and str(release["databaseId"]) != matches[0]):
        raise SystemExit("Expected a single, unpublished draft")
    endpoint = f"repos/{repo}/releases/{release['databaseId']}"
    print(run("gh", "release", "upload", tag, "--clobber", *(dist / n for n in names)))
    uploads = json.loads(run("gh", "api", endpoint))["assets"]
    expected = {name: "sha256:" + record(dist / name)["sha256"] for name in names}
    if {a["name"]: a["digest"] for a in uploads} != expected:
        raise SystemExit("Draft upload did not match the verified files")
    if preview and run("gh", "api", f"repos/{repo}/commits/staging", "--jq", ".sha") != commit:
        raise SystemExit("Superseded while uploading; draft kept private")
    print(run("gh", "api", "-X", "PATCH", endpoint, "-F", "draft=false",
              "-f", f"make_latest={'true' if stable else 'false'}", "--jq", ".html_url"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    pair = commands.add_parser("assemble")
    pair.add_argument("inputs", type=Path)
    pair.add_argument("dist", type=Path)
    pair.add_argument("commit")
    commands.add_parser("publish").add_argument("dist", type=Path)
    args = parser.parse_args()
    if args.command == "assemble":
        assemble(args.inputs, args.dist, args.commit)
    else:
        publish(args.dist)
