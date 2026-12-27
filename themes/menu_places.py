"""Where everything stands in the four drawn menus. Used by source/menus.py (pictures) and menu_part.py (look files)."""
MENUS = [('STAGE', 'Stage'), ('LIST', 'Big list'), ('GRID', 'Picture grid'), ('PAGE', 'Manga page')]
SIZES = (28, 40, 54)                       # icons; the pixel icons are 24, 48 and 48
STAGE = (76, 166, 88, 88)                  # the tile in the middle
BAR = (204, 58)                            # the bar of the list; its picture is 216 wide
ROW_AT, ROW_STEP = 32, 47                  # first row of the list, and from row to row
POP = (90, 106)                            # the selected tile of the grid
PANELS = [[(6, 24), (150, 24), (133, 144), (6, 143)], [(157, 24), (234, 24), (234, 96), (144, 107)], [(143, 114), (234, 103), (234, 176), (139, 146)],
          [(6, 150), (131, 151), (234, 184), (234, 234), (6, 252)], [(6, 259), (112, 251), (100, 314), (6, 314)], [(119, 250), (234, 241), (234, 314), (107, 314)]]
LINE = [(20, 304, 200), (70, 9, 90), (70, 9, 90), (70, 9, 90)]     # position line: x, y, length


def cell(i):
    return 10 + i % 3 * 75, 30 + i // 3 * 95


def pop(i):
    x, y = cell(i)
    return min(max(x - 10, 2), 238 - POP[0]), min(max(y - 10, 24), 318 - POP[1])
