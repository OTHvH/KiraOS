# KiraOS

**My own software for a counterfeit Nokia 2720 Flip. It starts by itself in place of the stock menu, with my themes, apps and games, and it gets a 2G flip phone onto WhatsApp, YouTube, Gmail, Instagram and the web over Bluetooth.**

<p align="center"><img src="images/kiraos.gif" width="230" alt="KiraOS running: start screen, menu, Snake, Pip, a comic, a Game Boy game and the themes"></p>

I bought a "Nokia 2720 Flip" that is a fake: inside there is no KaiOS and no Snapdragon, but a **MediaTek MT6260** with 4 MB of memory. No app store, no internet, a menu nobody can change, and no documentation for any of it. I decided to make it mine. **53 hours after the first question it started with my own menu, with no computer connected.**

> [!IMPORTANT]
> KiraOS is **not for the genuine Nokia 2720 Flip**. That one has a different chip and a different system. This is for the MT6260 clone with software `J072F`. On any other phone the addresses in this code are wrong, and writing to its storage can destroy it.

## Try it in your browser

The [simulation](web/) is the phone itself, drawn and working: the same C files that run on the phone, compiled to WebAssembly instead of ARM. 21 apps, five themes, both screens, saves that stay.

- Live: **https://othvh.github.io/KiraOS/** (once GitHub Pages is switched on for this repository)
- Or download this repository and open `web/index.html`. It needs no server and no install.

[![The simulation](images/simulation-page.png)](web/)

## What it does

| | |
|---|---|
| **System** | Lives in 90 KB of free memory inside the phone's own firmware. Calls, texts, camera and radio keep working, recoloured to match the theme |
| **Permanent** | 175 changed bytes in one 4 KB block of storage. The rest is one 18 KB file on the memory card |
| **Themes** | Every screen, dark and light, switching at sunset. Five menu styles, a themed lock screen, and the small screen on the lid |
| **Apps** | Photos with an enhancer, Notes with word completion, Books, Manga, Manhwa, Calculator, Calendar, Converter, Paint, Timer, PIN lock, Battery, Settings |
| **Games** | Snake, Bricks, 2048, Mines, Pip (a platform game with its own levels) and a Game Boy player |
| **Internet** | Browser, Google, WhatsApp, YouTube, Gmail and Instagram, with video, sound, voice messages and calls in turns. Through a PC, or through an iPhone with no PC at all |

![The five themes, dark and light](themes/previews/all-looks.png)

## From this to that

| Before: the menu it came with | The first code of mine on the phone | A web page through the iPhone |
|---|---|---|
| <img src="images/photos/before-menu.jpg" width="250" alt="The original menu"> | <img src="images/photos/it-works.jpg" width="250" alt="The phone shows coloured bars and IT WORKS"> | <img src="images/photos/iphone-page.jpg" width="250" alt="example.com as text on the phone"> |

## The hard parts

- **The chip is not the one on the label.** Nothing written about the 2720 Flip applied. I read the chip's identity over USB and worked from the firmware up.
- **15 KB to start from.** My start program has to fit in the chip's tiny internal memory, so I pack the 18 KB system to 13.5 KB with an rANS compressor written for this.
- **No free storage.** The "empty" area I had planned to use was not empty. The rehearsal caught that before anything was written, and the starter shrank to **188 bytes, hidden where the factory had stored two names**.
- **The 64 GB card was invisible** until it was cut down to a 30 GB FAT32 partition.
- **WhatsApp on a phone with no internet, over a Bluetooth link made for headsets.** That took a hidden browser, a picture codec, a TCP/IP stack of my own on the phone, and ten seconds of patience.

All of them, with what went wrong and how it was solved: **[docs/PROBLEMS.md](docs/PROBLEMS.md)**.

## Read on

| | |
|---|---|
| [The whole story](docs/STORY.md) | From an unreadable memory card to a phone that boots my software, hour by hour |
| [Problems and solutions](docs/PROBLEMS.md) | Every wall I hit |
| [How it works](docs/ARCHITECTURE.md) | The system, the apps, the files on the card, and how to write an app |
| [Hardware](docs/HARDWARE.md) and [firmware](docs/FIRMWARE.md) | What I found out about the MT6260 clone: registers, keys, screens, functions |
| [Making it permanent](docs/PERMANENT.md) | 175 bytes, and how I made sure they would not kill the phone |
| [Internet over Bluetooth](docs/INTERNET.md) | The PC way and the iPhone way |
| [Simulators and tests](docs/SIMULATORS.md) | The whole phone in Python, the phone in a browser, and pretend users |
| [Tools](docs/TOOLS.md) and [building](docs/BUILD.md) | Every program and script used, and how to build it all |
| [File formats](docs/formats/) | Themes, books, comics, the internet protocol |

## What is where

```
phone/        what runs on the phone: system, apps, starter, internet, Game Boy, first experiments
card/         what goes on the memory card, ready built
web/          the simulation in the browser
internet/     the PC program and the iPhone script
simulator/    the whole-phone simulator (runs the phone's real firmware, bring your own)
themes/       the theme workshop: drawings, fonts, icons and the builder
tools/        backup readers, firmware unpacker, uploaders, converters
docs/         the documentation
```

## Who did what

This is my project: the idea, the goals, the design and product decisions, and every risk taken with the phone were mine. I directed and supervised every step, ran every version on the real hardware, found the faults nobody could see in a simulator, and decided what was good enough and what had to be done again.

I worked with an AI assistant for the reverse engineering, for writing and debugging code in C, ARM assembly, Python, C# and TypeScript, and for reading the firmware's machine code. The code comes from that work, and I'd rather say so than let you guess.

## Not included, on purpose

- The phone's original firmware, or any piece of it. The tools read **your own** backup.
- Anything that identifies my phone or me: backup, IMEI, logs, sign-ins.
- Six themes I made from pictures of anime characters. They belong to their owners and stay on my phone.
- The advertising block list, because of its licence. [How to add one](docs/INTERNET.md#advertising).

## Before you try this on a phone

Everything in `phone/permanent` writes to the phone's storage. A mistake there can leave you with a dead phone. I accepted that for a cheap clone with two backups; decide for yourself. Loading KiraOS into memory over USB changes nothing on the phone and is gone after a restart.

## Licence

My code and art: [MIT](LICENSE). Included work of others: [THIRD_PARTY.md](THIRD_PARTY.md).
KiraOS is a hobby project and has nothing to do with Nokia, HMD, MediaTek, KaiOS, or the services it can open.
