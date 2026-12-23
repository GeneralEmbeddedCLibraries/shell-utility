# Shell utility

Desktop tool for embedded devices with a command line on a serial port, for
Windows and Ubuntu (24.04 and 26.04):

- **COM**: port list, connect, automatic reconnect
- **CLI**: console with completion (Tab), history search (Ctrl+R), find (Ctrl+F) and custom commands
- **PAR**: device parameters as a tree or a table
- **PLOT**: live plots and recording to CSV
- **CTRL**: control cards for parameters

The device must answer the commands of the
[CLI module](https://github.com/GeneralEmbeddedCLibraries/cli). The full list is
in the tool: About > Device API description.

C++17, Qt 6 Widgets, CMake. See [CHANGE_LOG.md](CHANGE_LOG.md),
[DESIGN.md](DESIGN.md) for the look and [CLAUDE.md](CLAUDE.md) for the
architecture.

## Install

- **Windows:** unzip the release and double-click `install.cmd` (no
  administrator rights). It adds Desktop and Start menu shortcuts. The tool is not code-signed, so Windows may warn: click
  "More info", then "Run anyway".
- **Ubuntu:** add the repository once, then install. New versions come with the
  normal system updates.

  ```
  sudo wget -O /etc/apt/sources.list.d/shell-utility.sources https://zigami.github.io/shell-utility/shell-utility.sources
  sudo apt update && sudo apt install shell-utility
  ```

- **Ubuntu without installing:** put the AppImage in a folder of your own, make it executable
  (`chmod +x`) and start it. The first start adds it to the application menu
  and puts an icon on the desktop.

On Ubuntu your account needs access to serial ports. Run this once, then restart:

```
sudo usermod -aG dialout $USER
```

If a USB device is busy for a few seconds after plugging it in, ModemManager is
probing it. Without a cellular modem you can remove it:
`sudo apt remove modemmanager`.

## Build on Windows

Install with the Qt Online Installer into `C:/Qt`: Qt 6.10.1 MinGW 64-bit with
Qt Serial Port, MinGW 13.1.0, CMake and Ninja. For another folder change
`QT_INSTALL_DIR` in `CMakePresets.json` and the paths in `.vscode/`.

```
cmake --preset release
cmake --build --preset release
```

`build/release/Shell_Utility.exe` starts directly. In VS Code: F7 builds, F5 debugs.

## Build on Ubuntu

Qt 6.5 or newer is needed. Ubuntu 26.04 has it; on 24.04 install Qt with the
Qt Online Installer and pass its folder as `CMAKE_PREFIX_PATH`.

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-serialport-dev
cmake --preset linux-release
cmake --build --preset linux-release
```

## Release

GitHub builds the releases (`.github/workflows/release.yml`).

1. Raise `VERSION` in `CMakeLists.txt`.
2. Add `## Vx.y.z - dd.mm.yyyy` at the top of `CHANGE_LOG.md`. Users see it in
   the update question.
3. Commit, tag it `x.y.z` or `vx.y.z` on `master` (git flow: finish the release
   branch) and push the tag.
4. GitHub builds the Windows zip, the AppImage, the Ubuntu package and
   `latest.json`, and drafts a release. Check it and press Publish.
5. The workflow "Apt repository" then puts the package into the apt repository.

Installed copies read `latest.json` of the newest published release at start and
offer the update. The address is `APP_UPDATE_URL` in `CMakeLists.txt`; it must
name this repository, and the repository must be public.

`scripts/release.ps1` builds only the Windows zip, for a test on your own PC.

### Apt repository, set up once

The repository is on GitHub Pages (branch `gh-pages`) and holds the newest five
releases. On the free GitHub plan the project must be public for this.

1. Make the signing key on Ubuntu or WSL: `scripts/make_apt_key.sh ~/apt-key.asc`.
2. Copy the content of that file into a new secret `APT_SIGNING_KEY` (Settings >
   Secrets and variables > Actions).
3. Keep the file in a safe place and never commit it. With a new key every user
   must add the repository again.
4. After the first published release: Settings > Pages > Deploy from a branch >
   `gh-pages`.

## Licence

The source code is under the MIT licence. The built program contains QCustomPlot
and is therefore distributed under the GPLv3. See [THIRD_PARTY.md](THIRD_PARTY.md).
