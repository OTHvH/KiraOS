# The whole story

December 2026, three evenings and two days.

## Day 1, 25 December: "can't we make this phone revive?"

**16:49. A memory card that does not exist.** It began as a small annoyance. The phone said "memory exhausted" after two photos, because it has about 25 KB of its own space for files. My 64 GB card did not show up in it at all.

The label under the battery says TA-1170, the genuine Nokia 2720 Flip. But I bought it knowing it was a clone, and clones have small chips inside that only read FAT32, while a 64 GB card comes as exFAT. I had no card reader, so the phone became the reader: connected as a USB disk, Windows saw a 58 GB drive. I cut it down to one 30 GB FAT32 partition. **17:18: the phone reads the card.**

**17:45. The real idea.** The internet on it was fake (Opera Mini opens and says "Failed to connect to the Internet"), the menu was somebody else's, and there was no way to install anything. So I asked the question that started this: can't we make this phone revive?

**18:01. What is in there?** Switched off and plugged into the PC, it reports itself as `0E8D:0003`, MediaTek's boot ROM. A small script asked it for its chip number: **6260**. Not the Snapdragon of the real phone, not even the MT6261 most clones have. An MT6260: one ARM7 core, 4 MB of storage, 4 MB of memory.

**18:05. Backup first.** All 4 MB, read twice, compared, identical. From here on every experiment had a way back.

**18:29. First code, first failure.** A program of a few hundred bytes, loaded into the chip's internal memory over USB, was supposed to draw on the screen. It hung while setting up the screen's clock. On another try the white camera light on the back went on: wrong register.

**18:53. "IT WORKS".** The second version drew four coloured bars and those two words. That was the moment I knew this would go all the way.

<img src="../images/photos/it-works.jpg" width="300" alt="Coloured bars and the words IT WORKS on the phone"> <img src="../images/photos/wrong-light.jpg" width="300" alt="The camera light on by mistake">

**19:33** Snake runs, and all 26 keys are mapped. **20:16** Version 4 loads apps from the memory card: my own app format. **21:09** Version 5 can save.

But this was my code *instead of* the phone. No calls, no camera, no radio. I wanted both.

**22:06. The phone boots inside a computer.** The firmware was unpacked (it uses a compression of MediaTek's own, called ALICE, plus LZMA) and brought up in a [simulator](SIMULATORS.md): the real firmware, thinking it is in a real phone. Now it could be read, traced and hooked without touching the hardware.

## Day 2, 26 December: living inside the firmware

**00:21. Version 6.** The first one that starts the phone's own software with my menu inside it. The screen blinked and stayed black. The simulator had been kinder than the hardware: one part of memory appears at its usual address only later during the start. **00:28: fixed, running.** From now on calls, texts and camera were there *and* the menu was mine. The simulator was corrected so that it fails the same way.

**02:24. Version 7.** Themes, a start screen, a back screen with the time, Notes, books and manga. **11:46. Version 8.** Five menu styles, a photo grid, a button on the side that jumps between apps. **13:27** onwards I used it like a normal phone and wrote down everything that bothered me: volume buttons that did nothing in my menu, the violet leftovers of the old design, a radio that did not stop.

**15:07.** Opening the browser restarted the phone. Every time. In every simulator it had worked. The reason is in [PROBLEMS.md](PROBLEMS.md#the-browser-restarted-the-phone).

**17:12** Web pages have sound. **19:42** The phone turns dark at sunset by itself. **21:49. Version 9.0**: PIN lock, a photo enhancer, videos sideways over the whole screen.

## Day 3, 27 December: internet without a PC, and no way back

**00:01. Version 9.1.** WhatsApp calls, Gmail, Instagram. Everything worked, through the PC.

**00:10.** The first web page through my iPhone, with no PC. Only simple text pages, but the way was open. **00:45** A test script on the iPhone answered the Nokia. **02:07** The first full browser over the iPhone, "very clear, very smooth", and faster than over the PC. Then a day of versions: black videos, a sign-in that froze, sound that came only after a reload, an iPhone that got hot. **20:56: version 1.6, final.**

<img src="../images/photos/iphone-answers.jpg" width="260" alt="The phone says: the iPhone answers"> <img src="../images/photos/battery.jpg" width="300" alt="The Battery app: the phone slept 898 times in 11 minutes">

**18:57. Version 9.3**, after a set of [pretend users](SIMULATORS.md#pretend-users) in the simulator had found eleven faults that I had not. **Version 9.4** answered the last question, why the battery empties so fast: a Battery app that reads how often the phone really sleeps. 1145 times in 13 minutes with the lid closed. So my software lets it rest. The main light took 144 mA; now it takes less.

**20:58. Permanent.** Until now everything was gone after a restart and had to be loaded over USB again. The plan was to write 8 KB, after a rehearsal that does every step except the writing.

- **21:25** First rehearsal: one red **NO**. The place I had chosen, more than 200 KB that looked unused, was full of data I knew nothing about. Writing there could have killed the phone.
- **21:40** Second rehearsal: the start itself works.
- New plan: no second block at all. The starter had to shrink to 188 bytes and move into the room of two factory names, inside the one block that changes anyway.
- **22:05** Third rehearsal: all green. **22:07** I said yes, knowing that this was the one step nobody could promise to undo.
- **22:19** Written, read back, verified. Battery out, battery in.

**22:23. It started with my theme. The phone runs my software.**
