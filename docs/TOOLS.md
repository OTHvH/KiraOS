# Tools

Everything used in the project, in the order in which it was needed.

## Finding out what the phone is

| Tool | Does |
|---|---|
| Windows `diskpart` | one 30 GB FAT32 partition on the 64 GB card |
| [phone-check](../tools/phone-check/phone-check.ps1) | asks the boot ROM over USB for its chip number and makes the full backup, read twice. PowerShell only, no install |
| [look-inside](../tools/look-inside/look-inside.py) | reads a backup on your own PC and says what is in it: screen driver, games, app systems. Skips the private part and hides long numbers |
| [firmware-only](../tools/firmware-only/firmware-only.py) | cuts the private part (IMEI, contacts, messages) off a backup |

## Reading the firmware

| Tool | Does |
|---|---|
| [unpack.py](../tools/firmware-reading/unpack.py) | unpacks MediaTek's ALICE code and the LZMA parts |
| [T.py](../tools/firmware-reading/T.py), [B.py](../tools/firmware-reading/B.py) | disassemble a place, with the constants and jumps resolved |
| [callers.py](../tools/firmware-reading/callers.py), [xr.py](../tools/firmware-reading/xr.py) | who calls this function |
| [ref.py](../tools/firmware-reading/ref.py) | who uses this text |
| [lits.py](../tools/firmware-reading/lits.py), [litb.py](../tools/firmware-reading/litb.py), [near.py](../tools/firmware-reading/near.py) | which addresses are used, and what is called next to a known function |
| [Capstone](https://www.capstone-engine.org/), [Unicorn](https://www.unicorn-engine.org/) | the disassembler and the processor emulator underneath |

## Running my code

| Tool | Does |
|---|---|
| [screen-test](../tools/screen-test/screen-test.ps1) | the first program on the phone, "IT WORKS" ([source](../phone/history/1-screen-test)) |
| [phone-menu](../tools/phone-menu) | the uploader that loaded KiraOS into memory for two days, copied new files to the card and set the clock. `simpc.py` tests it with a pretend phone |
| `arm-none-eabi-gcc`, `as`, `ld` | the compiler |
| [pack.py](../phone/start/pack.py) | the rANS packer for the system |
| [make_app.py](../phone/make_app.py) | puts an `.APP` file together |
| [permanent/session](../phone/permanent/session) | the rehearsal and the writing |

## Content

| Tool | Does |
|---|---|
| [themes](../themes) | draws the themes with HTML and Chrome, Pillow and numpy |
| [books-converter](../tools/books-converter/program/convert.cs) | turns .epub, .txt, .cbz and folders of pictures into files for the phone. Pages are drawn on the PC, so every language works |
| [words](../tools/words) | makes the word lists for Notes |
| [make_levels.py](../phone/make_levels.py) | the levels of Pip |
| [web/build](../web/build) | the simulation in the browser, with `clang`, Binaryen and Asyncify |

## Bluetooth and internet

| Tool | Does |
|---|---|
| [bluetooth-test](../tools/bluetooth-test) | finds out which Bluetooth services the phone answers to |
| [internet/pc](../internet/pc) | the PC side: C#, Chrome DevTools protocol, sound taken from the page |
| [internet/iphone](../internet/iphone) | the iPhone side: TypeScript, a web view, hls.js |
| Playwright, Chromium, WebKitGTK, Mono | tests of both without the devices |
