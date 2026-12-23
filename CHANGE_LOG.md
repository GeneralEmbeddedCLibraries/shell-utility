# Change log

One section per version, newest first: `## Vx.y.z - dd.mm.yyyy` with Added,
Changes and Fixed. The update question shows the section of the new version, so
write each item on one line.

---
## V0.1.0 - 23.12.2026

### Added
- This is the first version of Shell utility. It runs on Windows and on Ubuntu 24.04 and 26.04.
- The COM page lists the serial ports, sets the baud rate and can reconnect automatically.
- The CLI page is a console like a terminal. Tab completes commands, Ctrl+R searches the command history and Ctrl+F searches the output.
- The CLI page can also store your own commands as buttons, add timestamps and show the commands other pages send.
- The PAR page shows the device parameters as a tree or a table. It reads and writes them, stores them in the device, and exports and imports them as CSV.
- The PLOT page plots parameters live and records them to a CSV file. It opens recordings without a device.
- The CTRL page has switches and sliders for parameters. You can export the layout and import it again.
- The Settings page sets the line termination, the prompt name and the parameter view.
- The tool checks for a new version at start and can install it. On Ubuntu, apt updates the installed package.
- The About page opens a PDF with every command a device must support.
