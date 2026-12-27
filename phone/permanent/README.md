# The permanent version

How it works, and why it is dangerous: [docs/PERMANENT.md](../../docs/PERMANENT.md). For one firmware only.

| File | What |
|---|---|
| `starter.s` | the 188 bytes in the phone's storage |
| `card.s` | the beginning of `KIRA`, the system as a file on the card |
| `rstart.c`, `rstart.s` | the program for the rehearsal: everything except writing |
| `wtool.c`, `wtool.s`, `sfi.h` | the program that writes the one block, and nothing else |
| `build.py` | builds all of it. With `-` instead of a backup: only `KIRA` and the two programs |
| `session/` | the PC scripts: rehearsal, and writing or restoring |
| `sim/` | the same steps in the simulator, with power cuts and broken cards |
