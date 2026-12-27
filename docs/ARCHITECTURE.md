# How it works

```
 power on
    |
 MediaTek boot ROM ── signed loaders ── main software (block 0x5000)
                                             |  one changed word
                                        starter, 188 bytes            phone/permanent/starter.s
                                             |  finds the file KIRA on the card, checks its sum
                                        system, 18 KB in free memory   phone/system/system.c
                                             |  takes the place of three functions of the firmware
            +--------------------------------+-------------------------------+
     pictures to the screens           a screen opens                  a key is pressed
     recolour, start screen,           our menu in place               side button, volume,
     back screen, lock                 of the phone's                  red key, lock
                                             |
                                        HOME.APP (the menu) ── any .APP file on the card
```

## The system

[system.c](../phone/system/system.c) lives in the firmware's free memory, `0xF03D8000` to `0xF03EEA00`. The phone's own software keeps running below it. Three things of the firmware are led through my code: the function that sends a picture to a screen, the one that enters a screen, and the list of functions that get a key.

When the phone wants to show its menu, `HOME.APP` opens instead. When the phone draws one of its own screens, its colours are exchanged for those of the theme on the way to the display. That is how even the call screen and the settings follow the theme.

If the card or the menu is missing, everything stays as it came from the factory. The system never writes to the phone's storage.

## Apps

An app is one `.APP` file: 512 bytes of head, a 48 x 48 icon, then Thumb code that can run at any address. The menu shows every app it finds in `APPS` on the card. An app gets one argument, a table with everything it may use, [nk.h](../phone/nk.h): drawing, theme fonts and colours, keys, files, saves, clock, microphone.

The smallest one that does something:

```c
#include "../nk.h"

void app(const struct nk *nk)
{
	nk->screen(0);
	nk->box(0, 0, 240, 320, 0, nk->look[L_BACK], nk->look[L_BACK]);
	nk->put(0, 20, 140, "Hello", nk->look[L_TEXT], nk->look[L_BACK]);
	nk->wait_key();
}
```

To add it:

1. Save it as `phone/apps/hello.c` and draw `phone/icons/HELLO.png`, 48 x 48.
2. Add the line `hello HELLO HELLO 16` to the list in [phone/build.sh](../phone/build.sh): source, file name, name inside, slot for its saves (one that is free).
3. Run `sh phone/build.sh` and copy `card/APPS/HELLO.APP` to the card.

Rules: at most 20 KB of code and variables together, no tables of pointers, and return when the red key comes (`K_END`).

Two apps need more room than that. The Game Boy player and the video decoder ask the phone's own memory pool for up to about 800 KB, load their engine from the card into it, and give it back when the phone needs it for a call or the camera.

## Saves

All apps share one file, `APPS\SAVES.SAV`: 576 blocks of 512 bytes. Each save is written to the older of two blocks, with a sum and a counter, and read back. If the battery goes in the middle, the other block is still good. The file never grows, so the card's file table is not touched.

What my code changes on the card: `SAVES.SAV`, `VOICE.WAV` (the last recording), `GAMEBOY\SAVES.GBS`, and photos that you enhance or delete yourself.

## The card

```
KIRA                      the system (made by phone/permanent/build.py)
APPS\HOME.APP …           the menu and the apps
APPS\LOOKS\*.LKS          themes, about 6 MB each, everything ready drawn
APPS\BOOKS, MANGA, MANHWA   books and comics, converted on the PC
APPS\GAMEBOY\*.GB         games, and ENGINE.BIN, the emulator
APPS\WORDS\EN.DIC, .NXT   word and next-word completion
APPS\WEB\FILM.BIN         the video decoder
APPS\WEB\ROAD.BIN         the TCP/IP stack for the way through the iPhone
APPS\PHOTOS\ENHANCE.BIN   the photo enhancer
```

## Themes

A chip like this can't blend, scale and smooth letters while you wait. So the PC draws every theme completely: letters, icons, digits for the clock in four styles, menus, volume bars, for dark and for light. The phone only copies rectangles. [themes/](../themes/) has the workshop, [LOOK-FORMAT](formats/LOOK-FORMAT.md) the format.

![Back screens of all themes in four styles](../themes/previews/back-screens.png)
