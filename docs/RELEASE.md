# Desktop downloads

The Windows wizard and Linux AppImage contain the same game media. They do
not download anything at install or launch. The developer build downloads
raylib and FFmpeg sources, the AppImage runtime and the Windows installer
compiler, pinned by SHA-256. FFmpeg is shared and restricted to the local
MOV/H.264/AAC playback path. The current packages are unsigned.

## Build a preview

Use the **Desktop** workflow's manual run for a build without publication.
A push to `main` or a pull request targeting `main` or `staging` also builds
without publishing. Download the **downloads** artifact for the tested pair.
It includes a Windows portable ZIP, a source ZIP with real LFS contents and
`SHA256SUMS`. GitHub's automatic source archives may contain LFS pointers.

For a local build from a checkout, install Git LFS, run `git lfs pull` and
use a clean working tree. For a normal development build and controls see
[the game index](INDEX.md#present--desktop-game-and-sandbox). To build the
release payloads use Linux x86_64, Ubuntu 22.04 as the glibc baseline, with
the packages listed in `.github/workflows/ci.yml` under **Install build tools**.
The build needs Bash, GCC, MinGW-w64, Python 3.10+, CMake, pkg-config, make,
NASM, X11/OpenGL headers, curl, xz-utils and squashfs-tools.

```bash
revision=$(git rev-parse HEAD)
python3 packaging/package.py source
for target in linux windows; do
  bash packaging/deps.sh "$target" "$PWD/build-deps/$target" 4
  bash packaging/build.sh "$target" "$PWD/build-deps/$target" "$PWD/build-$target" "$revision"
done
bash packaging/check.sh "$PWD/build-deps/linux" "$PWD/build-checks"
```

Use fresh build directories. When starting from the extracted source ZIP,
use the release commit for `revision` and skip the source creation step.
Build outputs go into each `build-*/dist/`. Run `sha256sum -c SHA256SUMS`
in the verified download folder to check published files.

To compile the installer, copy the Windows Play ZIP to a Windows x64 machine
with PowerShell 7. Run from the matching source tree, substituting the CMake
version and the path to the ZIP:

```powershell
$v = '0.1.0'
Expand-Archive ".\BikiniBottom-$v-win-x64-Play.zip" -DestinationPath .\play
.\packaging\windows\build.ps1 -Stage "$PWD\play" -Output "$PWD\dist" -Version $v
```

The separate `windows-tests.zip` and `package-profile.exe` are CI inputs only.
The Windows runner executes CTest and compiles Setup from the Play ZIP.
A fresh runner checks the actual installation, optional shortcut, upgrades,
backups and uninstall. Linux verifies the AppImage's bundled libraries and
FUSE-free launch on both the build system and a newer runner. On both platforms,
`--smoke-test` checks every packaged asset against its compiled path, size and
SHA-256, decodes video and audio from all seven movies, then saves, reloads and
collects a crop. Each release check separately removes the intro, removes the
Perfume Shop and changes one byte of Man Ray's rig. Each case must fail and
name the affected file. Restore each file before testing the next case.

For a silent local check, give `TOWN_SAVE_PATH` a **new, unused** path. Smoke
creates and removes a private directory there. It opens no display or speakers.
For example, from a configured build directory:

```bash
TOWN_SAVE_PATH="$PWD/smoke.v1" ./bikini-bottom --smoke-test
```

`packaging/check.sh` covers both video modes. A `TOWN_VIDEO=OFF` development
build explicitly skips movies and still checks all its assets and saves.
Downloads require video. The checks use raylib 6.2 or newer. Before a stable
release, also verify real display, sound, input and save continuity by hand.

## Update and recovery

- Keep `AppId=BikiniBottom.win-x64`, the game mutex, executable name and
  per-user save paths stable between versions. Increment the version in
  `CMakeLists.txt` for new releases. Use the same Setup wizard for updates.
- The default program path is `%LOCALAPPDATA%\Programs\Bikini Bottom`.
  Setup reuses a previous custom path and checks that the game is closed.
  It rejects installing an older numbered version over a newer installation.
- Windows keeps `layout.v1`, `.town1`, `.town2`, `.town3` and `.audio`
  (suffixes on `layout.v1`) in `%LOCALAPPDATA%\bikini-bottom`. Before
  replacing files Setup copies the existing saves into a new dated folder
  in `Backups`, compares SHA-256 hashes and aborts on a failed backup.
  Neither saves nor snapshots are part of the uninstaller's file list.
- To recover, quit the game, keep a separate copy of the current files, then
  copy the desired `layout.v1*` files from a completed backup into the save
  directory. Ignore `.partial` directories. On Linux, back up the XDG save
  directory manually before replacing the AppImage.
- If saving fails, keep the window open. Check free space and write access,
  then retry the switch or quit. **Go back** resumes the previous view and
  autosave attempts. **Quit without saving** needs a second confirmation.
  The game loads the last committed file and ignores a leftover `.tmp`.
  An unsupported Story slot cannot be opened, replaced or deleted in-game.
- Each town, Sandbox layout and audio settings file has an empty `.lck` file next to the
  save. Leave it in place. The operating system releases the lock when
  the writer closes or exits, even after a crash. Backups need only the
  actual saves and settings. If a second window changes or deletes a town,
  the older window cannot overwrite it. There is no automatic merge.
  Sandbox checks that it can read the existing layout while holding the
  lock. Use one window: edits in another supported layout can still be
  overwritten. Close older game builds before playing.
- Sound changes are saved separately. Each window updates only the levels
  or mute setting it changed. If saving fails, open **Settings** and choose
  **Retry save**. At exit, the game resolves the town first. The sound prompt
  lets you retry or confirm that you want to discard unsaved sound changes.
- The game flushes and syncs each staged file before replacing the old one.
  Windows uses `_commit` and `MoveFileExA` with `MOVEFILE_REPLACE_EXISTING`
  and `MOVEFILE_WRITE_THROUGH`. Linux uses `fsync`, `rename` and a best-effort
  sync of the containing directory. The interruption tests check process
  crashes and call order; actual power-loss durability depends on storage.

## Publication and rollback

1. Enable Actions, protect `staging` and `main`, and require PRs and the
   **Linux AppImage**, **Windows installer** and **Verified downloads** checks.
   Protect `v*` tags. Route feature PRs to `staging`; promote by PR to `main`.
2. A `staging` push publishes a uniquely tagged prerelease after all checks.
   For an RC, tag a tested staging revision `vX.Y.Z-rc.N` and push that tag.
   For a public beta, include player-facing notes in `docs/releases/vX.Y.Z-beta.N.md`
   before promoting `staging` to `main`. After the **Desktop** checks pass on the
   merged `main` commit, tag that commit `vX.Y.Z-beta.N` and push only that tag.
   For example, `git tag v0.1.0-beta.1 <tested-main-sha>` followed by
   `git push origin refs/tags/v0.1.0-beta.1`. Use the CMake version and a positive
   sequence number. The tag reruns both platforms and publishes the pair as a
   GitHub prerelease. Previews, betas and RCs leave Latest alone. A push to
   `main` alone never publishes.
3. After [desktop review](https://linear.app/hexdigest/issue/HEX-31) and
   [save review](https://linear.app/hexdigest/issue/HEX-310), set the GitHub
   Actions variable `STABLE_REVIEWED_SHA` to the approved full main commit.
   Tag it `vX.Y.Z` matching CMake and push that tag. Only this channel can
   update Latest. The publish job alone has write access.
4. Publication checks the paired manifests and checksums, uploads one draft
   and verifies the five GitHub asset digests before making it visible.
   A failed draft is not a release. Retry the failed job with the same
   artifacts. Investigate conflicting drafts manually; never replace a
   published tag or its assets.
5. To roll back Latest, run `gh release edit vPREVIOUS --latest` with the
   previous known-good stable tag. Publish a higher-version fix for installed
   users. Do not write old-format saves over newer progress.
