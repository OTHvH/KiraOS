# Simulators and tests

Every test on the real phone costs a restart, a cable and a photo of the screen. So almost everything ran in a simulator first. There are three.

## 1. The phone in a browser: [web/](../web/)

For showing it, and for playing. The apps' C files are compiled to WebAssembly. Not a copy, the same files: [build.py](../web/build/build.py) takes the system functions that apps use out of `system.c` and replaces only what touches hardware. An app on the phone simply waits in the middle of a function for a key. A browser can't do that, so Binaryen's *Asyncify* folds the stack away and unfolds it again when the key comes.

Differences from the real phone: no calls, camera, radio or music (those belong to the phone's own software), no internet apps, no sound, and your computer's speed instead of an ARM7's.

## 2. The whole phone: [simulator/](../simulator/)

[boot.py](../simulator/boot.py) runs the phone's **real firmware** from its real entry point with [Unicorn](https://www.unicorn-engine.org/), and pretends to be the hardware around it: both screens, keys, memory card, flash chip, clock, interrupts, the drawing engine, the lid. This is where hooks were found, crashes traced and versions tested before they touched the phone.

It needs a backup of your own phone. The firmware is not in this repository.

```
sh simulator/lab.sh my-backup.bin          # unpacks it, builds everything, sets up /tmp/b
cd /tmp/b && python3 ram.py 95 ram.snap    # a whole start with KiraOS, about 100 seconds
```

The result is `ram.png` with both screens, and a snapshot that other scripts go on from:

<img src="../images/whole-phone-simulator.png" width="376" alt="First start in the simulator: the phone's own language list in the colours of my theme, and my clock on the back screen">

*A first start in the simulator. The phone's own language list already has the colours of my theme, the outer screen has my clock, and the date is the 1 May that this phone falls back to.*

| Script | Does |
|---|---|
| `ram.py` | a start over USB, with everything the boot ROM and the loaders do |
| `inject.py`, `run7.sh` | puts a new system into a saved start |
| `mk.py`, `rc.py`, `keys.py` | press keys, make pictures |
| `monkey.py`, `monkey9.py`, `mlock.py`, `mflip.py`, `stress*.py` | random keys for hours, also on the locked phone and with the lid opening and closing |
| `ce.py` | enhances photos and then checks the whole card |
| `tasks.py`, `bt.py` | what the phone's tasks are waiting for |

The scripts are the working tools from those three days, short and sometimes rough. The paths in `/tmp` are set up by `lab.sh`.

It can't do everything: there is no sound chip, no radio and no real sleep. Each time the real phone behaved differently, the simulator was corrected so that it fails the same way.

## 3. Pretend phones and pretend PCs

- [appsim.py](../internet/tests/appsim.py) and `sim_web.py` run one internet app with a pretend Bluetooth link.
- [tests-whole-phone](../internet/tests/tests-whole-phone) runs the whole firmware with a pretend radio. It found the crash that the smaller tests had missed.
- [simpc.py](../tools/phone-menu/simpc.py) is a pretend phone for the PC scripts, so that they could be tested without a cable.
- [internet/iphone/test](../internet/iphone/test) runs the iPhone script in Chrome and in WebKit, with pages that behave like YouTube and WhatsApp.
- [phone/permanent/sim](../phone/permanent/sim) cuts the power at 264 points while the storage is being written.

## Pretend users

Random keys find crashes, but not annoyances. So there are pretend users too:

- [simulator/pretend-users](../simulator/pretend-users) plays through days on the simulated phone: opens an app, uses it, closes the lid, comes back, goes on. Each step gives a picture and the time until the screen first and last changed, so that slow, half-drawn and frozen pages stand out.
- [users.mjs](../internet/iphone/test/users.mjs) has characters for the internet part: a reader, one who does mail, one in an endless feed, a forgetful one, an impatient one, and a masher who hits everything.

Before version 9.3 they found eleven faults, among them a freeze in Messages and Contacts, half pages in Books, and internet apps that said "open Browser again" when they were not Browser.
