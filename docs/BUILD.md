# Building

Everything on the card is in the repository already built. To build it yourself you need Linux (or WSL) with:

```
sudo apt install gcc-arm-none-eabi binutils-arm-none-eabi clang lld python3-pil python3-numpy
npm install -g binaryen        # only for the browser simulation
```

| Command | Makes |
|---|---|
| `sh phone/build.sh` | all apps, the enhancer and the Game Boy engine, into `card/APPS` |
| `sh phone/system/build.sh` | `out/system/SYSTEM.BIN` |
| `sh phone/start/build.sh` | `out/system/START.BIN`, for loading over USB. Build the system first |
| `python3 phone/permanent/build.py - phone/system out/kira` | `out/kira/KIRA`, the system as a file for the card |
| `sh phone/internet/build.sh` | Browser, Google, WhatsApp, YouTube, Gmail, Instagram |
| `sh phone/internet/iphone-app/build.sh` | the iPhone app |
| `sh phone/internet/film/build.sh`, `road/build.sh` | `FILM.BIN` and `ROAD.BIN`, into `out/internet` |
| `python3 themes/make_all.py` | all five themes, needs Chrome |
| `python3 web/build/build.py` then `web/build/make_card.py` | the browser simulation. `WASM_OPT` is the path of `wasm-opt` if it is not found |

## The same bytes

With `arm-none-eabi-gcc` 13.2 this repository gives, byte for byte, the files that run on my phone: `KIRA`, the rehearsal and the writing program, the internet apps, `FILM.BIN`, `ROAD.BIN` and the menu with its apps. Two small apps come out slightly different, Notes and the Game Boy front end. For Notes, `card` has the tested file, so building replaces it.

## On the phone

1. Make sure it is this phone. `tools/phone-check/phone-check.ps1` must say MT6260, and the firmware must be `J072F`.
2. Make a full backup with the same script (`-Backup`), twice, and keep it to yourself. It contains your IMEI.
3. Copy the contents of `card` to a FAT32 card of at most 32 GB (or a partition of that size).
4. Try it from memory first: phone off, start the script, plug in the cable. `tools/phone-menu` has the uploader I used, `out/system/START.BIN` is its `start.bin`. A restart undoes everything.
5. The permanent way is in [PERMANENT.md](PERMANENT.md). Read all of it first.
