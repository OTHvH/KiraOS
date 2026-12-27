# The phone's own software

Notes from reading the firmware `J072F`. The addresses are for this one firmware, and odd addresses are Thumb functions. The names are mine, from what the code does. The firmware itself is not in this repository: [unpack.py](../tools/firmware-reading/unpack.py) unpacks it from your own backup.

## How it is packed

| Where in storage | What | Where it runs |
|---|---|---|
| 0x800, 0x3000 | two signed start-up parts, never to be changed | chip memory |
| 0x5000 | main software, runs directly from storage | 0x10005000 |
| 0xC5758, 0x18E5C4 | two LZMA parts, with the ALICE code as their dictionary | 0xF02650CC, 0xF025BCD4 |
| 0x19F574 | ALICE: MediaTek's own packing, unpacked by the chip while it runs | 0x10251200 |
| 0x367344 | end of what I know, dense data follows | |
| 0x3A0000 | the phone's private data (IMEI, contacts, settings) | |

ALICE, as I worked it out by comparing packed bits with running code: blocks of 64 halfwords, a table with the start of each block, and for each halfword 3 bits that say how long the index into a dictionary of common halfwords is (4, 6, 7, 9, 10, 11 or 13 bits), or that the halfword follows as it is. The second half of each block starts at a whole byte.

## Our system in it
- Lives in free memory 0xF03D8000 to 0xF03EEA00 (about 90 KB).
- `install()` runs just before the phone starts its tasks (0x1000617D). It takes the place of the function that sends pictures to a screen (0xF0261BBC). When the back screen first changes, it also takes the place of `screen_enter` (0xF02A0514) and adds our function to the list for keys (0xF008E47C + 106 * 12 + 4). The phone fills these two later than `install()`.
- The phone's menu is screen 0xBB4B, entered at 0x103FC1E1. Ours opens instead.
- Phone apps are opened with the phone's own functions, listed in `phone.h`.
- A key pressed while the screen light is off only switches the light on.

## Useful places
- Home screen 0x6CF0. Main layer 0xF00CA968, back screen layer 0xF00CAAB8.
- Files: open 0x10036035, close 0x1003603F, read 0x100322D5, write 0x10034599, seek 0x10049EFD, size 0x100301EB, find 0xF0260071 and 0xF0260211 (both take one extra last argument, give 0), end 0xF0261037. The card is E:. Buffers must start at a multiple of 32.
- Battery 0xF0149B81 (0 to 4). Signal: the table of small signs at 0xF00D3830. New messages 0x10397FB5().

## The start from the PC (`phone/start`)
1. The program waits until the red key is held. The phone looks at that key (0x1001C690) to choose between a normal start and its charging screen.
2. It copies the phone's first loader from storage 0x800 to 0x70006600, leaves out its check of itself (that needs the boot ROM), and changes its jump at 0x70006A48. The loader starts the clocks and the big memory.
3. Our system goes to 0xF03D8000. The big screen lights up as a sign.
4. The second loader starts (0x10003FB4, 0x10003EFC, 0x100030BC). Its last jump (0x700056C8) comes to us. The back screen lights up as a sign.
5. The first part of the main software (0x100054BC to 0x100056E8) runs from a copy, which ends with `install()`.

## Without the memory card

- `menu_there()` in system.c tries to open APPS\HOME.APP each time the phone wants its menu. If that fails (no card, or the card has no HOME.APP), the phone opens its own old menu, and the back screen stays the phone's own.
- Not tested: pulling the card out while our menu is open, and a card that a computer is using over USB.

## First real test of version 6 (26 December 2026)

- Seen: the big screen blinked and stayed black. Our start program and the phone's first loader ran, then our memory check failed.
- Cause: the big memory is only at 0x00000000 after the first loader. The main software makes it appear at 0xF0000000 later (0x10006130, register 0xA0531000 = 0xF000001B). Before that, reads there give nonsense.
- Repaired: `start.c` now uses 0x003D8000 and 0x003EE000 until then. The simulator (ram.py) now behaves the same way and fails with the old start.bin.

## Version 7

- Screen numbers: start 0x6CF0, our menu 0xBB4B, volume 0xBB52, number entry 0x6D75, pop-up 0x1701, lists 0x6311, player 0x8964, quick panel 0xBB51, wheel of icons 0xBB53, browser 0xBB58, files 0x982D, recorder 0x870E, contacts 0x209F, message editor 0xAF33. The one that is drawn: 0xF010A5CC.
- Main screen: `main_screen()` in system.c keeps the phone's own start screen away and draws ours. Layers: main 0xF00CA968, over 0xF00CAC08, back 0xF00CAAB8, picture pointer at +36.
- Colours: the phone's list of colour functions at 0xF0261694 is copied and its converter replaced by `tint()`. `fit_picture()` repairs what the phone draws from pictures. 0x001F means "see through" to the phone.
- Clock: set 0x102D7B31 (seven bytes: second, minute, hour, day, month, weekday with 0 = Sunday, year from 2000), alarms again 0x1030EFC5, read 0x103A3180. After a lost battery the phone starts at 1 May 2019. The PC script puts the PC's time behind `NKPCTIM` in start.bin; the system adds the time that has passed and sets the clock at the first start screen.
- Recorder: start 0x103EFA61, stop 0x10407BED.
- Free memory for our system now ends at 0xF03EEA00; the copied start code sits at 0x003EEA00.
- Simulator fault, repaired: the "screen is done" event could come before the phone waited for it, and then everything stopped. A real screen takes milliseconds.

## Version 8

- Side button = phone code 31. Its light handler 0x1031D0DD sits in the key list and is wrapped by `side_hook()`. With the light off, the button only switches the light on, as before.
- Opening the menu: `open_menu` 0x103F2B35 makes the menu group first. Entering the menu directly fails when that group is not there yet.
- Start film = screens 0x816B and 0x8167, switch-off film = 0x825A and 0x825B: `draw_curtain()` draws there. The first seconds of the start are the phone's own.
- Writing fields: the editor has its own white layer, `recolour_paper()` gives it the look's colours.
- Power-off list 0xBB55, calculator 0xA377, new contact 0x20A9 and 0x20AA.
- "Cellular data" in the quick panel changes only the byte 0xF0137B65, and only the drawing of that button reads it. It does not touch calls or internet.
- Drawn menus: block NKMN in the look files, see [LOOK-FORMAT](formats/LOOK-FORMAT.md); read by `take_menu()` in `home.c`.

## Music by folder, version 8.2

- The player opens with 0x103B3339 and looks through the whole card once after switching on. Its state is at 0xF00F1C58, the folder it is in at 0xF00F1C74 ("E:\\"), state at +0x18, depth at +0x1A. The "searching" screen 0x896D comes right after that is set up, so `screen_comes()` adds the chosen folder there. The byte 0xF00F02A4 = 1 makes it look again at its next opening.
- Its Options are list 0x897C on the list screen 0x6311. List records: 0xF0329D94 + 16 * (number - 0x897C) = parent, count, kind, text number, a word, pointer to the entries. Our entry is 0x897B, which does nothing in the phone, with text 0x7EE4 written over. Chosen entry of the open list: 0xF00F96E0.
- A phone app that is already open under our menu does not open again. `turn()` then calls 0xF029402D, which goes to the first screen as the red key does, and opens it once more. It does not do so when our menu came from the first screen: then the phone has a reason of its own (no SIM card, no headphones).
- After a new folder is chosen the player's group 0x897B is closed first (0xF02A8B35), otherwise it would not look again.
- A key we keep from the phone does not renew its light: call `light_on(1)`.

## Version 8.4

- Closed or open: byte 0xF0149FA8, 0 = closed, 1 = open. Closed, the phone's light handler 0x1031D0DD turns the light on and off with the side button and swallows other keys while it is dark.
- Light: *(0xF008D50C), byte 3 main, byte 0x13 back; 0xF010EE48 = 1 when dark.
- Brightness: the quick panel writes level 1 to 5 in byte 5 of that struct. 0x1003279C(0, level) sets a pulse output (0xA0740020) that this screen's light doesn't use, then calls the power chip through the pointer 0xF00BBDD8 (normally 0x10009641) with 0x138A and the level, then 0x1389. The chip takes the current of each light from the bytes 0xF00D5AA0 (0 = white camera light, leave it; 1 to 3 = main screen), in mA, always 48. Our `power()` sits in that pointer and sets 8, 20, 32, 40 or 48 there. Registers 0xA0700C20/C30/C40 then read 13, 43, 133, 143, 153. Closed, the phone itself uses level 1 for the inner screen.
- Ring volume 0xF0157E20 (0 to 7, set 0x1038AB4D), mode 0xF0157E08 (1 sound, 2 silent, 3 vibrate, set 0x10389AB9). In vibrate the level stays 1. The player ignores volume 0, so `hush()` pauses the song there.
- Player: state 0xF00F2731 (1 plays, 2 waits), volume 0xF00F274D (0 to 16), set 0x103A3899(6, 0xC0|n), pause 0x103CB439, go on 0x103CBC2D, next: 0xF013634C = 1, u16 0xF008DF22 = 2, then 0x103E9049(1).
- Radio: plays? 0x1039E585, power 0x103CC701, volume byte 0xF00F31EF (0 to 6), set 0x103C3C19; it ignores that while it searches. Screens 0x8836 and 0x883D.
- Calls there: 0x103A5A31(15, 0x7FFF, 0) > 0.
- Back screen: 0xF02CC32D points the screen part at it, 0xF02CC295 back at the main one; between them `layers_show()` sends layer 0xF00CAAB8.
- The queue of the sound part holds 50 messages. If that part hangs while a song plays, the phone restarts itself after some seconds.
- Trap: calls into the phone's operating system (timers, messages, memory) with interrupts off, or messages under another task's number, restart the phone. See [the protocol](formats/INTERNET-PROTOCOL.md).

## Version 8.9

- The cover: message 0x39DB (byte 4: 8 opens, 9 closes) goes to 0x103056DD, which sets the byte 0xF0149FA8 and sends event 0x6553 (opens) or 0x6554 (closes) to everyone in a list, like the one of the keys. The list of 0x6554 is at *(0xF008EB4C); its first entry, 0x10307479, is replaced by our `shut_hook()`, because a later one may end the round. When it closes, the phone itself goes to its start screen; our welcome picture is drawn there then, so it is ready when the phone is opened.
- To play that in the simulator: call 0x103056DD on the phone's own task (at 0x1031D0DC, with a key that comes up) with r0 = a block that has 8 or 9 in byte 4.
- The list after holding the red key (0xBB55): chosen line in byte 0xF0137B69 (0 Lock, 1 Back, 2 Restart, 3 Power off), its OK is 0x103B2A99. The phone's own Lock does nothing visible, so `key_hook()` takes OK on line 0.
- `holds` = 2 locked, 1 welcome, 0 nothing. Other screens (calls, alarms) come over it as usual, and it is there again afterwards.
- `now_mode()`: 0 in Settings = by the sun. Compared with a real calculation of the sun for three years: at most 10 minutes off. `follow_sun()` looks at it each time the start screen or the back screen is drawn. In the kept settings, plain = 1 means that mode was saved by 8.9 or later.
- Look files: offset 88 = the locked picture.

## Version 9.1
- The PIN record is 4 bytes: low half the low 16 bits of the mixed PIN, high half the minutes (5 to 30). A 9.0 record (32 mixed bits) counts as 30 minutes; PIN.APP rewrites it the first time it opens (`repaired()`).
- home_state[H_PIN] = the minutes, 0 = no PIN. H_TYPED = 1 once the PIN was typed since the start; before that PIN.APP turns the PIN off without asking (the way out for a forgotten PIN).
- `used_at` is set by every key while open, by closing the phone, and when the start screen comes back while open (the end of a call). `long_ago()` is looked at on the start screen and at the first key after opening.
- `home_draw()` sends the picture in 20 strips of 16 rows, 9 ms apart, when it follows the lock or the welcome.
- The build has two more switches, -fno-schedule-insns2 and -fno-tree-loop-im: smaller packed, START.BIN has about 290 bytes left.
- Looks: `source/menus.py` had a fixed width of 40 icons; now it follows the number of icons (white squares in the drawn menus otherwise).

## Version 9.0

- Files: rename 0xF025E633(from, to), delete 0xF025FF55(path); both give 0 when done. Lent memory: get 0xF02C62D9(size, top, function), give back 0xF02C6631, largest 0xF02BB641, list at *(0xF00D8F6C). The third argument must be a function; 0x1002D657 does nothing.
- **When the screen light goes off, the phone lets its timers wait, so an app of ours stands still until there is light again.** Work that takes longer needs `light_on(1)` (0x103A5C11) now and then, as in `progress()` of enhance.c.
- Lock with a PIN: `locked()` = `holds` is 2 and home_state[H_PIN] is set. Then `our_part()` runs PIN.APP whatever led there, `key_hook()` keeps all keys on the start screen, and `back_to_lock()` closes what was reached by a key from a call, alarm or message. The phone's quick panel (0xBB51) and old menu (0xBB53) are closed at once: random keys showed that the old menu can come when the flip opens at the wrong moment.
- H_PIN: 0 none, 1 set but not typed since the start, 2 typed. In 1, PIN.APP turns it off without asking: that is the way out for a forgotten PIN. The record in SAVES.SAV is "PIN     ", 4 bytes, the number mixed. It keeps others from looking, it is no protection of the card.
- `long_ago()`: 30 minutes, by `used_at` (date and minutes), looked at on the start screen and when a key comes there; never while an app of ours is in front.
- Simulator faults, repaired in sd.py: a time slice that ended inside the start of a card transfer made it happen twice, which wrote sectors into the next cluster. Test: `STOPEVERY=7` ends slices there on purpose, `OLDSIM=1` brings the fault back.
- Tests: `ce.py` (photos, checks the whole card afterwards; `FULL=7` = card full), `cp.py` (lock), `mlock.py` (random keys on the locked phone), `side90.py` (sideways internet app).
