# Design

Dark, neutral theme in the greys of VS Code. The accent, the blue of VS Code buttons,
is only for controls, never for large areas. Read this before changing the UI.

- [resources/styles/style.css](resources/styles/style.css): global stylesheet.
- [src/GuiCommon.h](src/GuiCommon.h): the same colours as constants.

Change a colour in both.

## Colours

| Colour | Hex | Constant | Used for |
|---|---|---|---|
| Accent | `#297aa0` | `GUICOMMON_BRAND_ACCENT` | Primary buttons, switches on, sliders, count badges |
| Accent light | `#3590b8` | `GUICOMMON_BRAND_ACCENT_LIGHT` | Hover |
| Accent dark | `#1f4150` | `GUICOMMON_BRAND_ACCENT_DARK` | Selection, disabled accent |
| Gray | `#6a6a6c` | `GUICOMMON_BRAND_GRAY` | Disabled text, status bar while disconnected |
| Gray dim | `#9d9d9d` | `GUICOMMON_BRAND_GRAY_DIM` | Dim text, inactive navigation, hints |
| Gray light | `#e7e7e7` | `GUICOMMON_BRAND_GRAY_LIGHT` | Normal text |
| Red | `#e02424` | `GUICOMMON_BRAND_RED` | Failed button flash, status bar when the device is lost |
| Error text | `#f14c4c` | `GUICOMMON_TEXT_ERROR` | Error texts and borders |
| Green | `#1f9d4d` | `GUICOMMON_BRAND_GREEN` | Done button flash, streaming, status bar while connected |

Blue is for controls and structure, green for done or connected, red for failed or
lost. The greys are neutral, without a tint. Do not add another shade of these.

| Surface | Used for |
|---|---|
| `#323233` | Header band with the page name and the logo |
| `#303031` | Navigation column |
| `#1e1e1e` | Page background, input fields, consoles |
| `#252526` | Cards, dialogs, popups |
| `#2d2d30` | Table headers, CTRL controls |
| `#3c3c3c` | Secondary buttons, separators, slider grooves |
| `#1b5069`, `#174054`, `#143342` | PAR group bars, level 1 to 3 (a closed group in the tree has the color of level 2) |

Changed values are light blue `#62b6d9` (`GUICOMMON_TABLE_FG_CHANGED`), because the
accent is too dark for text. Success and warning texts: `#53c653`, `#e5c07b`.

## Typography

Montserrat (`GUICOMMON_FONT_FAMILY`), embedded as Regular, Italic and Bold and
registered in `main.cpp`. Consoles use Consolas. Symbols that Montserrat lacks use
Segoe UI Symbol. Both have Linux substitutes, set in `main.cpp`.

Sizes (px): header 20 bold, card title 16, buttons 16 bold, section title 14,
card text and inputs 14, tables 12.

## Window layout

Navigation column on the left, a header band above the page with its name and the
logo, status bar below. Pages are cards on the page background: a `QGroupBox`
with property `card` = `true`. Pages have no titles of their own.

## Widget conventions

Widgets opt into a style through dynamic properties, set in the .ui file or in
code (`setProperty("primary", true)`):

| Property | Effect |
|---|---|
| `card` | Card group box |
| `cardTitle` | Card heading |
| `sectionTitle` | Heading inside a card |
| `fieldName` / `fieldValue` | Label and value of a name/value row |
| `separator` | Thin line between sections |
| `primary` | accent main action of a card |
| `secondary` | Grey secondary action |
| `iconOnly` | Square icon button |
| `segment` = `first` / `middle` / `last` | Checkable buttons joined into one toggle |
| `tableAction` | Small flat button in a table cell |
| `cardAction` | Small flat button on a CTRL control (cross, gear) |

Rules:

- On/off options are a `ToggleSwitch`, not a plain check box.
- PAR tree view: the tree card runs the full page height on the left; on
  the right a toolbar card (Read All, Store All, pop-out; Export, Import,
  Show only changed; Hide groups; search) above the detail card. The two
  switches there have their text first, right-aligned, and the switch at the
  right edge (`ToggleSwitch::setSwitchOnRight`), so switches and text line
  up; everywhere else the switch comes first. Parameter names line
  up in one column. Tree and right column are split in
  the middle. Rows show the value as text, in the table colours (see PAR
  rows below), and a thin range bar for
  where the value sits between min and max, the default as a Gray dim
  mark: accent for every parameter, read-only too, on a `#4a4a4a` groove that
  stays visible on both stripes. Switches and the slider are only in the detail card, where the
  slider marks the default the same way. Buttons that send a request (Write, Set to
  default, Read) flash green or red with the answer, like Read All; Add
  to watch and Add to Control also flash yellow when the parameter is
  already there.
- PAR tree groups are blocks: every top group is a rounded block (6 px,
  `#2d2d30` border, 8 px apart) with a Gray header, darker
  (`#215c78`) when closed, so only open groups stand out. Subgroups are
  headings inside the block: capitals, bold, 10 pt, `#cccccc` (level 3 8 pt and
  Gray dim), a line from the name to the count, a `#2d2d30` line above.
  Each subgroup level moves 20 px right (heading, IDs and names; values,
  units and range bars stay in their columns), with a 2 px guide line down
  its rows (`#3c3c3c`, level 3 `#1c4558`). The selection starts on the
  guide line of the parameter's own subgroup, and its accent edge takes the
  place of that line. Every header ends in a count chip (a
  accent light dot when values are changed) and a round fold arrow: the only
  place that opens or closes a group, round hover, down when open (accent
  light on subgroups), up when closed.
- PAR table subgroups (up to 3 levels) show their level by brightness: level 1
  bars are Gray, level 2 `#215c78` and level 3 `#1c4558`
  (`GUICOMMON_TABLE_HEADER_COLOR_L2`/`_L3`), lower bars (34, 30, 28 px),
  level 3 names not bold, names indented 16 px per level. A 4 px rail in
  each subgroup's bar colour runs down the left edge of its bar and of all
  its rows in the ID column (`GuiCommonPaintGroupeRails`), so it shows where
  a subgroup ends.
- Expand all and Collapse all are small icon buttons (two boxes, plus or
  minus) at the right end of the PAR column titles, in table and tree.
- Table rows (COM ports, PAR tree and table, PLOT channels): stripes of the page and card surfaces, `#1e1e1e` and `#252526`
  (`GUICOMMON_TABLE_BG_EVEN`/`_ODD`), so light text stands out. COM marks
  only the port plugged in last, on accent dark.
- PAR rows (tree and table): ID and unit Gray dim, names in normal text,
  values white (read-write bold, read-only not bold), changed values accent
  light. The detail card shows a read-only value in normal text too. The selected parameter is on accent dark with a 3 px accent edge at
  the left end of the row (`GUICOMMON_TABLE_BG_CURRENT`/`_EDGE_CURRENT`);
  there all text is white, ID and unit `#cccccc`, a changed value white too
  (accent light is too weak on accent dark).
- Choices of 2 to 4 options are a `segment` toggle.
- Small settings that belong to one item open in a `SettingsPopup` from a
  button next to it (CTRL slider range, PLOT signal style), not in a dialog.
- Menus (`QMenu`, global rule in style.css) look like the combo box lists:
  `#252526`, `#3c3c3c` border, accent selection. A menu that opens from a
  button sits 4 px below it and is at least as wide. Offer only the choices
  that work; with a single one, the button does it right away, no menu (PAR
  Add to Control on a read-only parameter).
- Lists of removable items use `RemovableRow` (the cross slides in on hover).
- Combo boxes in cards need a minimum width for themselves and their popup
  view; the card rule cannot size them to the items.
- While disconnected, pages keep their content and show it with the inputs
  disabled (stale values stay visible); nothing resumes on reconnect.
- Feedback in tables is a short row flash (success, warning, error colour),
  status text uses the `GUICOMMON_TEXT_*` colours.

Reusable widgets are in `src/menus/`: `ResponsiveBox` and `ToggleSwitch`
(promoted widgets in .ui files), `RemovableRow`, `SettingsPopup` (created in code). See CLAUDE.md for
how they behave.

## Icons

- `resources/icons/navigation/`: page icons (Tabler Icons, 1.6 px line), white PNGs of
  96 px that `NavigationButton` tints: dim, white under the mouse, white on a
  `#48484a` tile for the shown page. Take new ones from the same set.
- `resources/icons/app_icon.ico`: the logo, transparent around the ring. `app_icon.png` is
  its 256 px picture, for the header, About and the Linux menu.
- `popOutIcon` and `settingsIcon` in GuiCommon are drawn in code.
