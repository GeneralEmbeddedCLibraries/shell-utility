# Shell utility

**See what your firmware is doing, and tune it while it runs.**

Shell utility connects to your embedded device over a serial port. Plot its
signals live, change its parameters with a slider and talk to it in a real
console, all in one window. The device describes its own parameters, so you
need no project files: choose the port, press Read All and start.

Free and open source, for Windows and Ubuntu.

![Live plots with two cursors](docs/images/plot.png)

[Install](#install) | [Change log](CHANGE_LOG.md) | [Does it work with my device?](#does-it-work-with-my-device)

## What you can do

### Plot signals live

Watch up to 16 signals at once, sampled as fast as every 10 ms. Measure time and
value between two cursors. Record for as long as you like to CSV and open the
recording later, without the device.

### Tune parameters

Every parameter comes with its value, unit, range, default and description.
Search them, change them and store them in the device. Export a setup to CSV and
import it into the next device.

![Parameters as a tree](docs/images/par.png)

### Build your own control panel

Put switches, sliders and live values where you want them. Save the layout and
load it again next time.

![Control cards](docs/images/ctrl.png)

### Work in a real console

Tab completes the commands of your device, Ctrl+R searches the history and Ctrl+F
the output. Save the commands you use often as buttons.

![Console](docs/images/cli.png)

## Does it work with my device?

Yes, if its firmware answers a small set of text commands such as `par_info` and
`watch_start`. The open source C
[CLI module](https://github.com/GeneralEmbeddedCLibraries/cli) has them. To write
your own, open About > Device API description in the tool: a PDF with every
command and its answer.

The console alone works with any device that talks text over a serial port.

## Install

**Windows.** Unzip the release and double-click `install.cmd`. No administrator
rights needed. The tool is not code-signed: if Windows warns, click "More info",
then "Run anyway".

**Ubuntu.** Updates come with the system updates.

```
sudo wget -O /etc/apt/sources.list.d/shell-utility.sources https://generalembeddedclibraries.github.io/shell-utility/shell-utility.sources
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

[DESIGN.md](DESIGN.md) describes the look and [CLAUDE.md](CLAUDE.md) the architecture.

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
