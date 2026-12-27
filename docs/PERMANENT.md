# Making it permanent

> [!CAUTION]
> This writes to the phone's storage. It fits exactly one firmware (`J072F` with the checksum in the scripts), and the scripts refuse any other. A mistake can leave you with a phone that never starts again.

For two days KiraOS was loaded into memory from the PC at each start. Every restart brought the old menu back. This is how it became the phone's own.

## What changes

One block of 4 KB at storage address `0x5000`, the first piece of the main software. In it, **175 bytes**:

- At `0x5714` to `0x57D4` the factory's PC tools left two names in a block called `MTK_ROMINFO`. I searched the whole firmware for a reference to them and found none. **188 bytes** of starter go there: [starter.s](../phone/permanent/starter.s).
- The word at `0x5700` is where the phone goes when it is ready to start its tasks. It now points to the starter.

Everything else is the file `KIRA` in the root of the memory card. An update is a new file, no more writing to the phone.

## What the starter does

1. It leads the function that sends pictures to a screen through itself, then lets the phone start normally.
2. With each picture of the back screen it opens `E:\KIRA`, reads it into free memory and adds up its sum.
3. If the sum is right, it jumps in and the menu is mine. If not (no card, card not ready yet, broken file), the phone goes on as it came, and with the next picture it looks again.

So a missing or damaged card can't stop the phone from starting.

## What is never touched

- Below `0x5000`: two loaders signed by the maker. Without them the phone is dead.
- From `0x3A0000` on: the phone's private data with its IMEI.
- The writing program, [wtool.c](../phone/permanent/wtool.c), has the one allowed address built in and refuses all others.

## How I made sure

1. **Two backups** of all 4 MB, compared bit by bit.
2. **Rehearsal** on the real phone ([test-run.ps1](../phone/permanent/session/test-run.ps1)): every step except erasing and writing. It checks the chip, its write lock, the software's checksum and the place to be written, and starts KiraOS through the real starter from memory. The first run said **NO** and saved the phone. See [PROBLEMS.md](PROBLEMS.md#no-room-in-the-storage).
3. **Simulated power cuts:** the writing was interrupted at 264 different points in the simulator. Restoring worked after every one.
4. **Bad cards** in the simulator: slow, missing, damaged, cut off, empty file.
5. The block is on the phone completely, and checked, before anything is erased. It is read back afterwards ([change.ps1](../phone/permanent/session/change.ps1)).
6. **Way back:** the same script writes the original block back through the USB boot mode, which works before any of the changed code runs.

What I could not test before: the boot ROM's own opinion of the changed block. That was the risk I took. It worked the first time.

## The earlier plan

[phone/history/3-permanent-two-blocks](../phone/history/3-permanent-two-blocks) is the design that failed the rehearsal: a bigger loader in a second block, in an area that turned out to be in use.
