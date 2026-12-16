"""Build the hydrated Source ZIP or stage one offline desktop payload."""
import argparse
import csv
import hashlib
import json
import re
import shutil
import subprocess
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = re.search(r"project\(bikini_bottom VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text())[1]
CODECS = ("avcodec", "avformat", "avutil", "swresample", "swscale")


def files(root):
    return {f.relative_to(root).as_posix() for f in root.rglob("*") if f.is_file()}


def record(path):
    return {"size": path.stat().st_size, "sha256": hashlib.sha256(path.read_bytes()).hexdigest()}


def archive(output, root, paths):
    with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in sorted(paths):
            path = root / name
            with path.open("rb") as f:
                if path.is_symlink() or f.read(40).startswith(b"version https://git-lfs"):
                    raise SystemExit(f"Expected a real file, not a link or LFS pointer: {name}")
            z.write(path, name)
    print(output.name, record(output))


def source(dist):
    # Read working files, not git archive: the latter can contain LFS pointers.
    result = subprocess.check_output(["git", "ls-files", "-z", "--",
        "CMakeLists.txt", ".gitattributes", ".gitignore", ".github/workflows", "README.md",
        "AGENTS.md", "docs", "packaging", "src", "tests", "tools", "assets"], cwd=ROOT)
    paths = result.decode().rstrip("\0").split("\0")
    for name in paths:
        if name.startswith(("assets/review/", "assets/moves-in/source/")) or name.lower().endswith(
                (".zip", ".exe", ".dll", ".log", ".pyc", ".town1", ".town2", ".town3")):
            raise SystemExit(f"Unexpected source archive entry: {name}")
    archive(dist / f"BikiniBottom-{VERSION}-Source.zip", ROOT, paths)


def copy_libraries(prefix, stage, windows):
    shutil.copytree(prefix / "licenses", stage / "licenses")
    if not files(stage / "licenses"):
        raise SystemExit("Missing dependency licenses")
    libs = stage if windows else stage / "lib"
    libs.mkdir(exist_ok=True)
    for name in CODECS:
        matches = list((prefix / "bin").glob(f"{name}-*.dll") if windows else
                       (prefix / "lib").glob(f"lib{name}.so.*"))
        if len({f.resolve() for f in matches}) != 1:
            raise SystemExit(f"Expected exactly one build of {name} in {prefix}")
        # Ship just the SONAME, not development links or import archives.
        lib = min(matches, key=lambda f: len(f.name))
        shutil.copyfile(lib, libs / lib.name)
    if windows:
        # No MSYS2 or MinGW runtime is present on a player's machine.
        allowed = {"advapi32", "bcrypt", "comdlg32", "gdi32", "imm32", "kernel32", "msvcrt",
                   "ole32", "oleaut32", "opengl32", "secur32", "shell32", "shlwapi",
                   "user32", "version", "winmm", "ws2_32", "ntdll", "ucrtbase", "crypt32"}
        available = {f.stem.lower() for f in libs.glob("*.dll")} | allowed
        for binary in [stage / "bikini-bottom.exe", *libs.glob("*.dll")]:
            imports = subprocess.check_output(["x86_64-w64-mingw32-objdump", "-p", binary], text=True)
            for dll in re.findall(r"DLL Name: (.*)\.dll", imports.lower(), re.I):
                if dll not in available and not dll.startswith("api-ms-win-"):
                    raise SystemExit(f"Unbundled Windows import: {binary.name} -> {dll}.dll")


def package(target, build, prefix, dist, commit):
    windows = target == "windows"
    stage = build / "play"
    if stage.exists():
        raise SystemExit(f"Use a fresh install directory: {stage}")
    subprocess.run(["cmake", "--install", build, "--strip", "--prefix", stage], check=True)
    media = set((build / "town-media.txt").read_text().splitlines())
    expected = media | {"controls.txt", "credits.txt", "bikini-bottom.exe" if windows else "bikini-bottom"}
    if files(stage) != expected:
        raise SystemExit(f"Install mismatch: {files(stage) ^ expected}")
    if sum(name.endswith(".m4v") for name in media) != 7:
        raise SystemExit("Player builds require all seven films")
    with (ROOT / "docs/runtime-assets.tsv").open(encoding="utf-8") as f:
        sources = {"assets/moves-in/" + row["path"]: row["sha256"]
                   for row in csv.DictReader(f, delimiter="\t")}
    if {name for name in media if name.startswith("assets/moves-in/")} != sources.keys():
        raise SystemExit("Imported media differs from docs/runtime-assets.tsv")
    copy_libraries(prefix, stage, windows)
    payload = {name: record(stage / name) for name in sorted(files(stage))}
    for name, digest in sources.items():
        if payload[name]["sha256"] != digest:
            raise SystemExit(f"Imported asset hash mismatch: {name}")
    manifest = {"version": VERSION, "commit": commit, "platform": target, "files": payload}
    (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print(f"{target}: {len(media)} game files, {sum(x['size'] for x in payload.values())} bytes")
    if windows:
        archive(dist / f"BikiniBottom-{VERSION}-win-x64-Play.zip", stage, files(stage))
        tests = {f.name for f in build.glob("*_test.exe")}
        if not tests:
            raise SystemExit("No Windows test executables")
        archive(dist / "windows-tests.zip", build, tests | {"CTestTestfile.cmake"})
        shutil.copyfile(build / "package-profile.exe", dist / "package-profile.exe")
    else:
        subprocess.run(["bash", ROOT / "packaging/linux/build.sh", stage, dist, VERSION], check=True)
        shutil.copyfile(stage / "manifest.json", dist / "linux.json")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["source", "windows", "linux", "version"])
    parser.add_argument("--dist", type=Path, default=ROOT / "dist")
    parser.add_argument("--build", type=Path)
    parser.add_argument("--prefix", type=Path)
    parser.add_argument("--commit")
    args = parser.parse_args()
    if args.target == "version":
        print(VERSION)
    else:
        args.dist.mkdir(parents=True, exist_ok=True)
        if args.target == "source":
            source(args.dist)
        elif not args.build or not args.prefix or not args.commit:
            parser.error("build, prefix and commit are required")
        else:
            package(args.target, args.build.resolve(), args.prefix.resolve(), args.dist.resolve(), args.commit)
