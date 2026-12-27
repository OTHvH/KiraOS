# Hardware

What I found out about the clone. **(real)** means seen on the real phone, the rest comes from its firmware and the simulator.

| | |
|---|---|
| Chip | MediaTek MT6260, ARM7EJ-S core, 32 KB cache |
| Storage | 4 MB serial flash, Winbond, ID `EF 40 16` (real) |
| Memory | 4 MB |
| Main screen | JD9853, 240 x 320, colours 5-6-5 (real) |
| Outer screen | ST7735S, 128 x 128, picture starts at 2,3 (real) |
| Firmware | `J072F`, MT6260, JD9853 |
| Card | microSD, FAT32 only, works with 30 GB (real) |
| Radio | 2G, FM, Bluetooth with music, headset and file transfer. No network profile of any kind |

<img src="../images/photos/keypad.jpg" width="320" alt="The keypad with Latin and Arabic letters">

## USB boot mode

Phone off, plug in the cable. On this phone **no key has to be held** (real). It shows up as `VID 0E8D, PID 0003`. The boot ROM accepts a program at `0x70008000` and jumps to it.

## Addresses

- **Memory map**, register `0xA0510000`: 2 = storage at 0 and memory at `0x10000000` (after a USB start), 3 = memory at 0 and storage at `0x10000000` (normal). The copy of the memory at `0xF0000000` appears only after `0xA0531000` is written.
- **Main screen:** command `0xA0450F80`, data `0xA0450F90` (real).
- **Outer screen:** command `0xA0450FA0`, data `0xA0450FB0`, select on pin 41. Its light is pin 16, high = on (real).
- **Lights:** `0xA0700C20`, `C30`, `C40` for the main screen, in steps of 4 mA. **`0xA0700C10` is the white camera light.**
- **Card:** controller `0xA0130000`, power `0xA07001C0`.
- **Clock:** `0xA0710014` seconds, `18` minutes, `1C` hours, `20` day, `24` weekday, `28` month, `2C` year from 2000. The numbers right behind them, `30` to `48`, are the alarm. Two versions of mine showed the alarm as the time.
- **Counter** with 32768 steps a second: `0xA0180104`. **Watchdog:** `0xA0030000`.
- **Cache:** write `0x13` to `0xA0530004` after new code was put into memory.
- **Sleep:** how often the phone slept `0x7000A408`, what keeps it awake `0x7000A418` and `0x7000A41C`, one bit each.

## Keys (real)

| Key | Code | Key | Code | Key | Code |
|---|---|---|---|---|---|
| Left soft | 46 | 1 | 13 | 9 | 39 |
| Right soft | 44 | 2 | 24 | * | 19 |
| Up, down | 8, 4 | 3 | 35 | 0 | 30 |
| Left, right | 2, 6 | 4 | 15 | # | 41 |
| OK | 0 | 5 | 26 | Volume up | 48 |
| Menu | 22 | 6 | 37 | Volume down | 50 |
| Back | 33 | 7 | 17 | Side button | 52 |
| Call | 11 | 8 | 28 | Red key | `0xA0730048` bit 0, 0 = pressed |

## Never touch

`0xA07000C0` to `0xA07001BF`, `0xA0700A00` and up (power supplies), `0xA0700C10` (camera light), and the storage controller `0xA0140000` outside of the [permanent](PERMANENT.md) tools. Never dial `*#6810#`.
