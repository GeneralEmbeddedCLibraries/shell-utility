# Shell utility

Desktop tool for embedded devices with a command line on a serial port. Runs on
Windows and Ubuntu 24.04 and 26.04.

**Plot** live values, measure with cursors, record to CSV.

![Live plots with two cursors](docs/images/plot.png)

**Parameters** in a tree or a table. Read, change, store, export and import them.

![Parameters as a tree](docs/images/par.png)

**Control** the device with switches and sliders.

![Control cards](docs/images/ctrl.png)

**Console** with Tab completion, history search and find.

![Console](docs/images/cli.png)

The tool can reconnect by itself when the device comes back.

The device must support the commands of the
[CLI module](https://github.com/GeneralEmbeddedCLibraries/cli). The full list is
in the tool under About > Device API description.

More: [CHANGE_LOG.md](CHANGE_LOG.md), [DESIGN.md](DESIGN.md) for the look,
[CLAUDE.md](CLAUDE.md) for the architecture.

## Install

**Windows.** Unzip the release and double-click `install.cmd`. No administrator
rights needed. The tool is not code-signed: if Windows warns, click "More info",
then "Run anyway".

**Ubuntu.** Updates come with the system updates.

```
sudo wget -O /etc/apt/sources.list.d/shell-utility.sources https://zigami.github.io/shell-utility/shell-utility.sources
sudo apt update && sudo apt install shell-utility
```

**Ubuntu without installing.** Make the AppImage executable (`chmod +x`) and
start it. It adds itself to the application menu and the desktop.

Ubuntu needs access to serial ports. Run this once, then restart:

```
sudo usermod -aG dialout $USER
```

If a USB device is busy for a few seconds after you plug it in, ModemManager is
probing it. Without a cellular modem you can remove it:
`sudo apt remove modemmanager`.

## Build on Windows

Install Qt 6.10.1 MinGW 64-bit with Qt Serial Port, MinGW 13.1.0, CMake and Ninja
into `C:/Qt`. For another folder change `QT_INSTALL_DIR` in `CMakePresets.json`
and the paths in `.vscode/`.

```
cmake --preset release
cmake --build --preset release
```

Start `build/release/Shell_Utility.exe`. In VS Code, F7 builds and F5 debugs.

## Build on Ubuntu

Needs Qt 6.5 or newer. Ubuntu 26.04 has it. On 24.04 use the Qt Online Installer
and set `CMAKE_PREFIX_PATH` to its folder.

```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-serialport-dev
cmake --preset linux-release
cmake --build --preset linux-release
```

## Release

1. Raise `VERSION` in `CMakeLists.txt`.
2. Add `## Vx.y.z - dd.mm.yyyy` at the top of `CHANGE_LOG.md`.
3. Merge into `master`, tag it `x.y.z` or `vx.y.z` and push the tag.
4. GitHub builds the Windows zip, the AppImage, the Ubuntu package and
   `latest.json`, and drafts a release. Check it and press Publish.
5. The workflow "Apt repository" adds the package to the apt repository.

At start the tool reads `latest.json` of the newest published release and offers
the update. `APP_UPDATE_URL` in `CMakeLists.txt` must name this repository, and
the repository must be public.

`scripts/release.ps1` builds only the Windows zip, for a local test.

### Apt repository, set up once

GitHub Pages (branch `gh-pages`) serves the newest five releases. The free plan
needs a public repository.

1. Make the signing key on Ubuntu or WSL: `scripts/make_apt_key.sh ~/apt-key.asc`.
2. Paste the file into a new secret `APT_SIGNING_KEY` (Settings > Secrets and
   variables > Actions).
3. Keep the file safe and never commit it. With a new key every user must add
   the repository again.
4. After the first published release: Settings > Pages > Deploy from a branch >
   `gh-pages`.

## Licence

MIT for the source code. The built program contains QCustomPlot and is under the
GPLv3. See [THIRD_PARTY.md](THIRD_PARTY.md).
