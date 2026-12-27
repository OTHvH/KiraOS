# Look file (.LKS), version 1 with two modes

Little endian. Everything starts on a 512-byte sector. Colours are 5-6-5, red high. Always follow the sector numbers in the head.

**Head, sector 0 (and the second head)**
| Offset | What |
|---|---|
| 0 | `NKLK` |
| 4 | u16 version, 1 |
| 6 | u16 number of icons, at most 32 |
| 8 | name, 12 bytes, filled with 0 |
| 20 | 8 colours, u16: 0 background, 1 text, 2 quiet text, 3 accent, 4 panel, 5 text on accent, 6 selected panel, 7 warning |
| 36 | u32 sector of the title font |
| 40 | u32 sector of the small font |
| 44 | u32 sector of the icons |
| 48 | u32 sector of the welcome picture |
| 52 | u32 sector of the head for the other mode, 0 = none |
| 56 | u16 mode of this head: 1 dark, 2 light |
| 60 | u32 sector of the back screens of this mode, 0 = none |
| 64 | u16 number of back screen styles, now 4 |
| 66 | u16 number of icons for the phone's own apps, now 19 |
| 68 | u32 sector of their names, built like sectors 1 to 3 |
| 72 | u32 sector of their icons in this mode, 5 sectors each |
| 76 | u32 sector of the start screen of this mode, 0 = none |
| 80 | u32 sector of the volume display of this mode, 0 = none |
| 84 | u32 sector of the drawn menus of this mode, 0 = none |
| 88 | u32 sector of the picture for the locked phone of this mode, 300 sectors like the welcome picture, 0 = none (older files) |

Sector 0 is the look's own mode. The second head shares the fonts and the names.

- **Sector 1:** app file names, 16 bytes each (8 letters, filled with spaces). **Sectors 2 and 3:** titles, 32 bytes each.
- **Font, 96 sectors:** height, 95, 0, 0, then 95 widths. Then one sector per letter from space to ~, 4 bits per dot, high half first, (width+1)/2 bytes per row. Digits are equally wide.
- **Icon, 5 sectors:** 16 normal colours and 16 colours for selected, then 64x64 dots, 4 bits per dot.
- **Welcome picture, 300 sectors:** 240x320, 5-6-5, with its text already in it.

## Back screens (128x128)
The phone only copies rectangles from the file to the screen. No fonts, outlines or mixed colours.

1. **First sector (offset 60):** `NKBK`, u16 number of styles, filled to byte 16. Then 16 bytes per style: name (12 bytes, filled with 0) and u32 sector of the style.
2. **First sector of a style:** 11 places of 12 bytes each: u8 x, y, width, height, u16 number of tiles, u16 sectors per tile, u32 sector of the first tile.
3. **Tiles:** 5-6-5, row by row without gaps, each starting on its own sector. Tile sector = first + number x sectors per tile.

| Place | Tile number |
|---|---|
| 0 whole picture, 128x128, with the ":" already in it | 0 |
| 1 hour, tens | 0 to 2 |
| 2 hour, units | 0 to 9 |
| 3 minutes, tens | 0 to 5 |
| 4 minutes, units | 0 to 9 |
| 5 weekday | 0 = Monday |
| 6 day, tens | 0 to 3, 0 is empty |
| 7 day, units | 0 to 9 |
| 8 month | 0 = January |
| 9 sign for a new message | 0 |
| 10 sign for a missed call | 0 |

Copy place 0 first, then the others. Leave out 9 and 10 when there is nothing new; to take a sign away again, copy place 0 and draw all places once more. Places never overlap, so when the minute changes only that place has to be copied. Styles now: Time below (the first, use it by default), Two lines, Time on top, Plain clock. More styles can be added later.

Other languages: the weekday and month words are in `DAYS` and `MONTHS` in `back_screens.py`, in one place. Tiles for one more language would be an extra list of places.

`Reader` in `build_looks.py` does all of this and draws the previews.

## Start screen (240x320)
Works like the back screens: only copied rectangles.

1. **First sector (offset 76):** `NKHM`, u16 number of styles (1), filled to byte 16. Then 16 bytes per style: name (12) and u32 sector of the style.
2. **First sector of the style:** 15 places of 16 bytes: u16 x, y, width, height, number of tiles, sectors per tile, then u32 sector of the first tile. At byte 256: the file names of the left labels, 8 bytes each, filled with spaces, in the order of the tiles. At byte 496: u16 text colour, u16 outline colour (for texts the phone writes itself), u16 number of left labels.

| Place | Tile number |
|---|---|
| 0 picture 240x320, with ":", "Menu" and "Camera" already in it | 0 |
| 1 to 4 time | the digit |
| 5 weekday | 0 = Monday |
| 6, 7 day | tens (0 is empty), units |
| 8 month | 0 = January |
| 9 signal | 0 to 4, 5 = no SIM |
| 10 battery | 0 to 4 |
| 11 new message, 12 missed call, 13 silent mode | 0, only when it is so |
| 14 label of the left key | its place in the list of names |

`Reader.start()` in `build_looks.py` draws it.

## Volume display
First sector (offset 80): `NKVL`, then built like `NKHM`. The style has 3 places: 0 upper part of the back screen (one tile), 1 lower part of the back screen (tile = level), 2 card for the main screen, 208x84 at x 16, y 118 (tile = level). Levels are 0 (says "Silent") to 7. `Reader.volume()` draws it.

## Drawn menus (Stage, Big list, Picture grid, Manga page)
A background, one-colour masks and a list of steps. One routine draws them all.

**Head (offset 84), 512 bytes:** `NKMN`, u16 number of menus (4), u16 number of mask sets.
- From byte 16, 32 bytes per menu: name (12 bytes), u32 sector of the background, u32 sector of the steps, u16 kind, u16 places per page, u16 columns, u16 number of lists, u32 sector of the same background without tiles (Picture grid only, 0 = none). It is shown where the last page has no app: 70x86 dots, from 10, 30, in steps of 75, 95. `source/empty_places.py` adds it at the end of a finished file.
- From byte 256, 16 bytes per mask set: u16 width, u16 height, u16 number of masks, u16 sectors per mask, u32 sector of the first mask, u8 font (0 title, 1 small), u8 1 = text in the middle, 2 bytes empty.

**Background:** 320 sectors, one per row: 480 bytes of 5-6-5, 32 empty. Row y = first sector + y.

**Mask:** 4 bits per dot, left dot in the high half, width / 2 bytes per row, rows without gaps. Mask n = first sector + n x sectors per mask. Dot = back + (colour - back) x mask x strength / 225. Both modes share the masks; only the colours differ.

**Sets:** 0 to 2 icons, 3 to 7 names, 8 to 11 the selected tile and bar, 12 battery (mask = level 0 to 4), 13 signal (0 to 4, 5 = no SIM). In sets 0 to 7 the mask number is the place of the app in this file: first the list of sector 1 (24), then the phone's own apps (19). Sets 0 to 2 have one more, the last: the icon for an app without a picture. Its name is written with the font of the set, in the box of the set (width and height of the name set).

**Steps:** 16 bytes each, at most 31 in a list, one list per sector. u8 what, u8 set, i8 place, u8 strength (1 to 15), u16 x, y, colour, width, height, range.

| What | Meaning |
|---|---|
| 0 | end of the list |
| 1 | icon of the app at this place |
| 2 | name of the app at this place |
| 3 | position marker: a filled rectangle of width x height at x + range x selected / (number of apps - 1), y |
| 4 | clock, small font, from x, y |
| 5 | battery |
| 6 | signal |
| 7 | shape, mask 0 of the set |

**Kind 0 (Stage, Manga page):** place counts from the selected app: -2, -1, 0, 1, 2. After the last app comes the first again. One list.

**Kind 1 (Big list 6 places, Picture grid 9):** place = position on the page. Draw list 0, but leave out steps 1 and 2 of the selected place and of places without an app. Then draw list 1 + selected place (sector of the steps + 1 + place).

Rows that change with a key press: Stage 166 to 309 and nothing above; Big list and Picture grid only the old and the new tile, and the marker at rows 9 to 12; Manga page 9 to 314. The marker of Stage is at 304.

`Reader.drawn_menu()` in `build_looks.py` draws them exactly this way, and `menu_preview.py` makes the previews from it. The places are in `menu_places.py` and `menu_part.py`, the backgrounds and shapes in `source/menus.py`.
