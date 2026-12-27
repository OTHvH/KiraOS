# Problems, and how they were solved

The order is roughly the order in which they hit me.

## The phone is not what it says

The label, the menu and the "about" page all say Nokia 2720 Flip. The genuine one is a Snapdragon with KaiOS. Everything written about it, tools, apps, firmware, was useless here. The boot ROM told the truth: `MT6260`. Only two open projects helped at all, [fernly](https://github.com/xobs/fernly) and [mediatek_flash](https://github.com/ilyakurdyukov/mediatek_flash), and neither knows this phone's screen, keys or software.

## A 64 GB card the phone could not see

- **Seen:** no card, "memory exhausted" after two photos.
- **Cause:** 64 GB cards come as exFAT. The phone only knows FAT32, and Windows does not offer FAT32 for disks this large.
- **Solution:** the phone itself as the card reader, and `diskpart` to make **one 30 GB FAT32 partition** (30000 MB) on the 64 GB card. The rest of the card stays unused.

## Fake internet

Opera Mini is installed and cannot connect. I found no menu for an access point. The "Cellular data" button in the quick panel is a dummy: in the firmware it changes one byte, and only the drawing of that same button reads it. `.vxp` apps, which some MediaTek phones can run, were a dead end as well. So the internet had to come over Bluetooth.

<img src="../images/photos/opera-error.jpg" width="260" alt="Opera Mini: Failed to connect to the Internet">

## The first program hung

The very first test stopped while it waited for the screen's clock. The clock has to be started the way the phone's own loader does it, in the same order. The second version did that and drew "IT WORKS".

## The wrong light

Looking for the light of the screen, one register switched on the **white camera light** instead. That register is on my list of things never to touch. The light of the small outer screen was a mystery too: it is not in the power chip with the others but on a plain pin, GPIO 16.

## Everything is too small

- **15 KB to start from.** A program sent over USB has to fit into the chip's internal memory, and what is free there is about 15 KB. The system is 18 KB. Solution: [pack.py](../phone/start/pack.py), an rANS compressor with probabilities that learn, tuned to this one file: 18,432 bytes become 13,501, and the unpacker in [start.c](../phone/start/start.c) is small enough to be worth it.
- **90 KB for the whole system** in the firmware's free memory. Version 9.4 has about 380 bytes left. New features had to become apps on the card.
- **20 KB for an app**, code and variables together. Notes uses 20,340 of 20,480 bytes and only fits with two compiler optimisations switched off. The Game Boy player and the video decoder are far bigger, so they borrow memory from the pool of the phone's own apps and give it back at once when the phone asks.
- **188 bytes** for the permanent starter, see below.

## Black screen in version 6

The first version inside the phone's own software blinked and went black. On the real chip the 4 MB of memory first exist only at address 0. The copy at `0xF0000000`, which all the firmware uses, is switched on later. The simulator had it there from the beginning, so nobody noticed. Both were fixed: the starter uses the low addresses, and the simulator now fails in the same way.

## The browser restarted the phone

Opening the Browser app restarted the real phone every time. My code called the phone's operating system (a timer) with interrupts switched off. The operating system treats that as a fatal error, number `0xB13`. A second trap was next to it: sending a message in another task's name is fatal error `0x431`. The parts of the firmware I had simulated until then did not include that check, so a new set of tests now runs the phone's **whole** software with a pretend radio.

## Timers that stop in the dark

When the screen's light goes off, the phone lets its timers wait. My apps simply stood still: photos stopped being enhanced, videos froze. Long work now asks for the light now and then.

## The phone can't listen and talk at once

For a WhatsApp call it must record and play at the same time. The firmware refuses, in two places. So calls work like a walkie-talkie: the PC listens for the other person's voice and switches over by itself, and one key says "I speak now".

## No room in the storage

The permanent version needs a little code in the flash chip that runs at every start. The plan used an area of more than 200 KB after the firmware that looked empty in my notes.

- **The rehearsal said NO.** It does every step on the real phone except the writing, and it checks that the place is empty. It was full of dense data of unknown purpose.
- **Solution:** use only the one 4 KB block that has to change anyway. In it, the factory left two names that nothing refers to. The starter was rewritten until it fit into their room: **188 bytes** of hand-made assembly that find the file `KIRA` on the card, check it, and start it.

More in [PERMANENT.md](PERMANENT.md).

## A theme that did not come back

Once, the phone started with the wrong theme although the settings were right. During the start the card is sometimes busy; one failed read was enough to fall back to the first theme. Now it tries again with the next picture, up to 15 times, and never changes what was chosen.

## Videos were black on the iPhone

Safari's engine leaves videos out when a page is photographed (WebKit bugs 280824 and 198107). Each video is now drawn onto a canvas and sent on its own as JPEG, ten times a second.

## Sound that WebKit does not give away

The iPhone does not let a script listen to a page's sound (WebKit bugs 266922 and 180696). The script now takes the sound pieces as the player loads them, unpacks them itself and sends them 1.95 seconds ahead, because the phone always buffers that much.

## WhatsApp froze while signing in

To sign in, you leave the page and open WhatsApp on the iPhone. Then iOS stops the page, and the sign-in never ends. A very quiet sound keeps it awake, and signing in with a phone number instead of the QR code avoids the second screen.

## Static in my voice messages

WhatsApp's recorder and the microphone sound I fed in ran at different speeds, and Safari's engine most likely made noise out of the difference. Now the sound is given to the page in its own clock, sample for sample.

## The iPhone got hot

Version 1.5 photographed the whole page 15 times a second whenever words lay over a video. Version 1.6 draws the words into the video picture and photographs the page every five seconds. The battery went from 94 to 91 % in about ten minutes of use.

## Battery empty in 15 minutes

I suspected my own menu. The firmware counts how often it sleeps, so I made an app that shows that number: 1145 times in 13 minutes. My software lets it sleep. What did cost power was the light, 144 mA at the usual brightness. The values in the light table are lower now.

## The clock goes back to 1 May 2019

Without battery the phone forgets the time and starts at midnight on 1 May 2019. That is how it is built: nothing keeps the clock alive. While the menu was loaded from the PC, the PC's time came with it. Now I set it by hand.

## Speech recognition on 4 MB

Free dictation was tested with a small recogniser on a PC, with sound in the phone's quality: 68 % of the words were wrong, and it needed over 100 MB. What works on the phone itself is recognising about 20 words that you taught it with your own voice (right at first try in 89 % of a test with 33 speakers). For everything else I chose **word completion**: 9.0 key presses per word became 3.6 in English.

## No key needed

Most guides say to hold a key while plugging in the cable to reach MediaTek's boot mode. On this phone it is not needed: switched off, cable in, and it answers.
