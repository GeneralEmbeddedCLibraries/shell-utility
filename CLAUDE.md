# CLAUDE.md

Shell utility: Qt 6 Widgets desktop app (C++17, CMake) for Windows (MinGW) and
Ubuntu 24.04/26.04. It talks to embedded devices over a serial port.
[README.md](README.md) covers building and releasing, [DESIGN.md](DESIGN.md) the look.

## Build

- Windows: `cmake --preset release && cmake --build --preset release`, or `debug`. Qt 6.10.1 in `C:/Qt`. The exe starts from `build/<preset>/`.
- Ubuntu: presets `linux-release` and `linux-debug`.
- Add new source files to `APP_SOURCES` in [CMakeLists.txt](CMakeLists.txt). Includes are relative to `src/`.
- There are no tests. Verify with a build and a device, on both systems when platform code changes.
- `scripts/check_names.sh` must stay clean. CI runs it.

## Architecture

`MainWindow` owns every page and does all wiring between pages in its constructor. Pages never reference each other. A new page needs a member, an `addWidget` call, a `NavigationButton` in `MainWindow.ui` and an entry with an icon in the `navigation` list.

CTRL and the live controls of PLOT are disabled until parameters are read (`updateParameterPages`, `PlotMenu::updateControls`). PLOT always opens, to view recordings.

CLI, PAR, PLOT and CTRL can move into a `PopOutWindow`. The widget is moved, not copied. `MainWindow::closePopOuts` must return every page before the main window is destroyed.

### Serial data path

- `ComMenu` owns the port. `SerialWorker` runs in its own `QThread`. Call it only with `QMetaObject::invokeMethod(..., Qt::QueuedConnection)`.
- Pages send with `transmitCommand(QString)` and echo into the CLI with `printCommand`.
- The line termination comes from the Settings page (default `\r\n`). CR and LF left at the ends of a received line are dropped.
- A line of only numbers and `nan` is a plot sample, any other line is normal (`CommonIsReceivedNewLineStream`). `SerialWorker::isTextLine` drops binary lines.
- ComMenu emits `ComPortNewLineReceived` (CLI) before `...Normal` (PAR, PLOT) or `...Stream` (PLOT). The "Verbose output" check in MainWindow relies on that order.
- `portClosed(true)` means the device vanished. After a disconnect nothing resumes. A user disconnect turns auto-reconnect off.
- Ports are listed in a separate thread, because it is slow on Windows.

### Device commands

Names are in [src/comm/Cli.cpp](src/comm/Cli.cpp). Answers carry no request ID, so each page tracks the command it waits for and ignores lines when idle. `DeviceInterface` ([src/core/DeviceInterface.cpp](src/core/DeviceInterface.cpp)) writes the Device API PDF. Keep it in step with the pages.

### PAR

Data:

- `Parameter` is a value type parsed from a `par_info` row. ParMenu replaces its list after every complete read (`;END`), so never keep pointers into it.
- `formatValue` is for display, `toCliValue` for `par_set` in full precision.
- Values passed between functions are always in CLI form: quoted text for a string (type 7, `""` for `"`), upper-case hex for a byte array (type 8). `displayText()` is what the user sees.
- For types 7 and 8, Min and Max are the length, at most 254. A `par_set` line has at most 1022 characters. Both directions use Latin-1. A string whose bytes are valid UTF-8 cannot be written back unchanged.
- `Parameter::splitCsv` honours quotes. A numeric row that splits into 11 fields on every comma is taken that way.
- A type above 8 is read-only raw text. Watch, Control, HEX/BIN, sliders and range bars are for numbers only.

Groups (`ParameterGroupes`):

- A line `:A:B:C` names the whole chain, up to 3 levels. `: ` is the root. Rows belong to the last group line above them.
- More than 3 levels or an empty segment logs a warning and becomes one flat group.
- A missing parent is created, a repeated path adds to its group. A group shows its own rows before its subgroups.
- `getGroupe` is the full path and the key for collapse, search and export.

Commands:

- Answers are matched to `activeParId`, not to a row. A write while another command waits goes into `writeQueue`, where the newest value per parameter wins.
- CSV import validates every row, asks, then sends one `par_set` at a time.
- `flashParameter` and `showParameterValue` update both views.
- Add to watch and Add to Control flash by `GuiCommonAddResult`: green done, yellow already there, red failed. CTRL answers synchronously through `controlsChanged`, PLOT through `watchAddResult`.

Views:

- Tree (default) or table, chosen in Settings. Only the shown view is rebuilt (`showParameters`). Search, filters, collapsed groups and the selection carry over.
- `ParTreeView` keeps copies for display. Every command goes through ParMenu by signals.
- The value column widens for HEX/BIN text but keeps the user's width in `m_valueWidth`. The range column hides while names have less than 160 px, its width stays in `m_rangeWidth`. Both happen in `fitValueColumn`, queued, because a width set inside the header's resize signal is overwritten.
- The DEC/HEX/BIN format is kept per parameter ID for the session. `rawBits` takes integers from the device text, because a float holds only 24 bits.
- `ParTreeView_Bits` sets its height in `resizeEvent`, because a layout in a scroll area ignores height for width.
- A slider writes on release, or 300 ms after keys or the wheel. It needs a finite range with at most 10000 steps.
- `QTreeView::scrollToItem` opens collapsed parents, so `applyFilter` scrolls only when the group is open.
- `findTableRow("")` returns -1, because group rows have an empty ID.
- The table's collapse animation repaints the whole viewport each step. The row-resize repaint of QTableView left stale rows.
- No switches in tree rows, on purpose. The detail card looks the same for all writable parameters.

### CTRL

- One `ControlCard` per parameter, added from the PAR right-click menu.
- Reads and writes go through `ParMenu::controlRequest`. ParMenu sends one only when none of its own commands waits, or no line came for 2 s. The first `OK`, `ERR` or `WAR` line is the answer.
- Export and Import save the layout only, never values. Import matches ID and name, checks the type (`isTypeAllowed`), cuts slider ranges, lists what it changed or dropped, asks, then replaces all cards. Import needs the port open, Export does not.

### PLOT

- The layout is built in code, not in the .ui file.
- `watch_rate` takes 10 to 60000 ms in steps of 10.
- Replot is the bottleneck. Plots use `QCP::phFastPolylines` and a pre-drawn point pixmap. OpenGL was measured and brings nothing.
- The X axis is stream time: sample count times period. After Stop/Run or a disconnect a new segment starts at the wall clock, so pauses show as gaps (a NaN sample). Leave NaN out when points are shown, the scatter rendering crashes on it.
- Graphs get only the shown span (`refreshView`). Drag or zoom stops following the newest sample (`m_following`) until Follow live.
- Record writes every sample to CSV (`StreamRecorder`). Channels and rate are locked meanwhile. Recording goes on over Stop/Run and ends when the port closes.
- `StreamHistory` indexes a recording: file position, min and max per 64 rows. Only the index is in memory. Up to 30000 rows in view are read raw, above that min/max per pixel.
- Import works without a device.

### CLI

- `CliConsole` is read-only for Qt. Typed text and caret are `m_input` and `m_caret`, drawn into the last block by `renderInput`. All keys go through its `keyPressEvent`. Output is inserted above the prompt (`appendLine`).
- Only Enter sends typed text, on purpose. A multi-line paste puts one line at a time to the prompt. Ctrl+R only takes the command to the prompt.
- `CliConsole_FindBar` swallows its keys. An Enter reaching the console would send the typed command.
- Tab completes `Cli::commandNames` and the names read from a `help` answer. The tool never sends `help` by itself.

### Settings and update

- `AppSettings` is the one place for saved settings (QSettings `ShellUtility`). Save how the user set up the tool, never device data.
- `AppUpdater` reads `latest.json` from `APP_UPDATE_URL`, checks the SHA-256 and installs. Windows runs `resources/update.ps1`, Linux renames the new AppImage over the running one. Only an installed copy updates itself. With the apt package (`isAptPackage`) the tool shows the apt command.
- GitHub redirects downloads. Resolve file names against the asked address, never `reply->url()`.

### Linux

- `main.cpp` uses X11 (`xcb`), because Wayland does not let a program place its windows. It also sets substitutes for Consolas and Segoe UI Symbol.
- `installDesktopEntry` in `main.cpp` adds the AppImage to the menu and desktop. On Windows `install.ps1` makes the shortcuts.
- `scripts/build_appimage.sh` fills `build/AppDir`. `scripts/build_deb.sh` packs it into `/opt/shell-utility`. `scripts/build_apt_repo.sh` and `.github/workflows/apt.yml` publish it.
- `ComMenu::checkPortAccess` tells the user how to join group `dialout`.

### QCustomPlot

Version 2.1.1 in [third_party/qcustomplot/](third_party/qcustomplot/), GPLv3. MinGW needs `-Wa,-mbig-obj`. Keep the changes marked `Local patch` when updating it.

## Gotchas

- A new page that sends commands in the background must join the "Verbose output" check in MainWindow, or its traffic floods the console.
- Remove event filters before deleting a watched widget. Deleting a widget under the mouse sends it a Leave event and crashes (see `RemovableRow`).
- Keep card content at its natural height with `setAlignment(Qt::AlignTop)`. An item with stretch counts as expanding.
- The global stylesheet is large. Do not use `QHeaderView::ResizeToContents` on tables that change often, do not hide rows one by one before `setRowCount(0)`, and do not call `setStyleSheet()` often.
- Never set `width` on QPushButton in the stylesheet. It drops the text from the size hint.
- A QMessageBox sizes itself from the minimum widths of its buttons. Long buttons need `setMinimumWidth(sizeHint().width())` after `ensurePolished()`.
- A character that Montserrat lacks makes Windows search all fonts, about 0.4 s. Give new symbols a font that has them, such as Segoe UI Symbol.
- `disableAllWidgets()` often runs in the constructor. Guard timers created later.

## Code style

Match the existing files: copyright and Doxygen header, `////` section banners, a `@brief`/`@param` block above every function, `@addtogroup` groups.
