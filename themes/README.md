# The theme workshop

Five themes of my own, each dark and light: **Dusk** (sunset), **Pixel town** (a cat and the moon), **Neon** (80s grid), **Sakura** (mountain and blossoms) and **Zellige** (Moroccan tiles). A theme is one `.LKS` file with everything already drawn, because the phone can only copy. The format: [LOOK-FORMAT](../docs/formats/LOOK-FORMAT.md).

![Start screens](previews/start-screens.png)

## Build

`python3 make_all.py` draws every theme again in about 30 seconds. It needs Pillow, numpy and Chrome (or set `CHROME` to its path). The files go to `looks/`, pictures of the result to `previews/`. The finished ones are in [card/APPS/LOOKS](../card/APPS/LOOKS).

## Change something

- **A picture or an icon:** swap it in `art/<theme>`, same name, and run `python3 build_looks.py NEON`.
- **Colours and fonts:** `LOOKS` and `OTHER` in `build_looks.py`.
- **Back screen:** `CROP` in `back_screens.py` moves the picture, `INK` changes the clock.
- **Start screen:** `SPOT` in `start_screen.py` moves the time.
- **Menus:** shapes in `source/menus.py`, places in `menu_places.py`.
- **A new theme:** draw it in `source/more.py` like Neon or Sakura, then add a line to `LOOKS`, `OTHER`, `BACK`, `CROP` and to `PIC` in `source/menus.py`.
- **An icon for a new app:** `ICONS` in `build_looks.py`, `N` in `source/more.py` and `A` in `source/screens.py`.

![The menu style Stage](previews/menu-stage.png)

Icons: Phosphor and Pixelarticons (MIT). Fonts: SIL Open Font License. Texts next to them.
