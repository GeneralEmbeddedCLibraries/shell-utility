# Design

Dark theme in the greys of VS Code. Read this before changing the UI. The accent
colour is only for controls and group bars, never for large areas.

A colour lives in two places. Change both:

- [resources/styles/style.css](resources/styles/style.css)
- [src/GuiCommon.h](src/GuiCommon.h)

## Colours

| Colour | Hex | Constant | Used for |
|---|---|---|---|
| Accent | `#297aa0` | `GUICOMMON_BRAND_ACCENT` | Primary buttons, switches on, sliders, count badges |
| Accent light | `#3590b8` | `GUICOMMON_BRAND_ACCENT_LIGHT` | Hover |
| Accent dark | `#1f4150` | `GUICOMMON_BRAND_ACCENT_DARK` | Selection, disabled accent |
| Gray | `#6a6a6c` | `GUICOMMON_BRAND_GRAY` | Disabled text, status bar while disconnected |
| Gray dim | `#9d9d9d` | `GUICOMMON_BRAND_GRAY_DIM` | Hints, inactive navigation |
| Gray light | `#e7e7e7` | `GUICOMMON_BRAND_GRAY_LIGHT` | Normal text |
| Red | `#e02424` | `GUICOMMON_BRAND_RED` | Failed, device lost |
| Error text | `#f14c4c` | `GUICOMMON_TEXT_ERROR` | Error texts and borders |
| Green | `#1f9d4d` | `GUICOMMON_BRAND_GREEN` | Done, streaming, connected |
| Changed value | `#62b6d9` | `GUICOMMON_TABLE_FG_CHANGED` | The accent is too dark for text |

Success text is `#53c653`, warning text `#e5c07b`. Do not add other shades.

| Surface | Used for |
|---|---|
| `#1e1e1e` | Page, input fields, console and plots with their cards |
| `#252526` | Cards, dialogs, popups |
| `#2d2d30` | Table headers, CTRL cards |
| `#303031` | Navigation column |
| `#3c3c3c` | Secondary buttons, separators, slider grooves |
| `#1b5069`, `#174054`, `#143342` | PAR group bars, level 1 to 3. Level 1 also on the PLOT sidebar handle, level 2 on a closed group in the tree |

## Typography

Montserrat, embedded. Consolas in consoles. Segoe UI Symbol for symbols that
Montserrat lacks. `main.cpp` sets their Linux substitutes.

Sizes in px: card title 16, buttons 16 bold, section title 14, card text and
inputs 14, tables 12.

## Layout

Navigation on the left, status bar below, the page in the rest. Pages have no
titles. A page is made of cards: `QGroupBox` with the property `card`.

## Style properties

Set them in the .ui file or with `setProperty("primary", true)`:

| Property | Effect |
|---|---|
| `card`, `cardTitle`, `sectionTitle` | Card and its headings |
| `fieldName`, `fieldValue` | Name/value row |
| `separator` | Thin line |
| `primary`, `secondary` | Accent main action, grey other action |
| `iconOnly` | Square icon button |
| `segment` = `first`, `middle`, `last` | Buttons joined into one toggle |
| `tableAction`, `cardAction` | Small flat button in a table cell or on a CTRL card |

## Rules

- On/off is a `ToggleSwitch`, never a check box. Two to four choices are a
  `segment` toggle.
- Settings of one item open in a `SettingsPopup` next to it, not in a dialog.
- Offer only choices that work. With one choice, the button does it without a menu.
- A menu sits 4 px below its button and is at least as wide.
- Removable list items use `RemovableRow`.
- A combo box in a card needs a minimum width, for itself and its popup view.
- While disconnected a page keeps its content with the inputs disabled.
- Buttons that send a request flash green or red with the answer, yellow when
  the item is already there. Table rows flash the same way.
- Table rows are striped `#1e1e1e` and `#252526`.

## PAR

- Tree card on the left with the full page height. Toolbar card and detail card on
  the right. The split starts in the middle.
- Rows: ID and unit Gray dim, value white, bold when writable, light blue when
  changed. The selected row is Accent dark with a 3 px accent edge and white text.
- The range bar shows the value between min and max, with a mark at the default.
  It hides when names get less than 160 px.
- Rows have no switches or sliders. They are only in the detail card.
- A top group is a rounded block, 6 px radius, 8 px apart. A subgroup is a heading in
  the block, 20 px further right per level, with a guide line.
- Only the round arrow in a group header folds the group.
- Table view shows subgroup levels by darker, lower bars (34, 30, 28 px) and a
  4 px rail along the rows.

## Icons

- `resources/icons/navigation/`: Tabler Icons, 1.6 px line, white 96 px PNG.
  `NavigationButton` tints them. Take new ones from the same set.
- `resources/icons/app_icon.ico`: the logo. `app_icon.png` is its 256 px picture.
- `popOutIcon` and `settingsIcon` in GuiCommon are drawn in code.
