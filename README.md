# SpongeBob: My Bikini Bottom

Build an underwater neighborhood around SpongeBob’s pineapple in this offline town builder. Cook Krabby Patties for hungry neighbors, go jellyfishing with Patrick, and keep an eye on Plankton.

![Neighbors ordering lunch, SpongeBob and Patrick catching jellyfish, and Mr. Krabs chasing Plankton](docs/town-scenes.jpg)

## Install

[**Download Beta 1 for Windows or Linux**](https://github.com/Hexdigest123/spongebob-moves-in/releases/tag/v0.1.0-beta.1) · [Release notes](docs/releases/v0.1.0-beta.1.md)

This unofficial community game includes the music and movies. The downloads are unsigned. Builds named `staging-…` on [GitHub Releases](https://github.com/Hexdigest123/spongebob-moves-in/releases) are development previews.

- **Windows x64:** Run the file ending in `-Setup.exe`. Accept the suggested folder or choose another, optionally tick **Create a desktop shortcut**, then click **Install**. Launch on Finish or open **Bikini Bottom** from Start.
- **Linux x86_64:** Download `BikiniBottom-linux-x86_64.AppImage`, then run these commands in the download folder:

  ```sh
  chmod +x BikiniBottom-linux-x86_64.AppImage
  ./BikiniBottom-linux-x86_64.AppImage
  ```

  Without FUSE, add `--appimage-extract-and-run` to the last command.

## Update and keep your town

Close the game and back up your towns first. Older builds may be unable to open a town after you expand it. On Windows, run the new installer over the existing installation. It remembers your folder and backs up your towns, Sandbox and sound settings in `%LOCALAPPDATA%\bikini-bottom\Backups`. Uninstalling keeps both the original saves and their backups.

On Linux, replace the AppImage. Saves live in `$XDG_DATA_HOME/bikini-bottom` (normally `~/.local/share/bikini-bottom`).

[Build and release instructions](docs/RELEASE.md)

## Contributor

Want to contribute a custom model or help in another way? Email [pierre@merckel.dev](mailto:pierre@merckel.dev) with a short description of your idea.
