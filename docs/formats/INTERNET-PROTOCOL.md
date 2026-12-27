# How the browser program on the PC and WEB.APP on the phone talk

Link: Bluetooth RFCOMM. Two ways, same talk on both:
1. The phone calls every paired device in turn on server channels 23, 26, 29 (no service lookup); the PC program waits on the first of them that is free. This is the normal way.
2. With Enter in the PC window, the PC calls the phone's channel for receiving files (service 0x1105, channel 5), borrowed while Browser is open.
The phone always speaks first (32 bytes, see below).

Small line on the waiting page, like b2-00: device (a = first paired), how the last call ended (0 nothing yet, 1 device not reached, 2 channel refused = our program is not there, 3 the phone's own code refused or no answer, 4 a good link was lost), then the phone's own number.

**Phone to PC**: only answers of 32 bytes, one when the link opens and one for each question.
`A5, taken u32 LE, key count u8, last 8 key events, 8 theme colours u16 LE, version, 5A`
- version byte: bits 0-2 = 2 (whole pictures; the first way had 1), bits 3-4 the site (0 Browser, 1 Google, 2 WhatsApp), bits 5-7 count how often the phone's picture memory began anew: then the PC sends everything again.
- taken = bytes the app has used since the link opened. Key event number n is at n % 8; a key code, or 0x80 + code when let go.
- The PC must say nothing before the first answer: without it, the phone's own file receiver is listening, not WEB.

**PC to phone**: `kind u8, length u16 LE, bytes`. Kind 1 = for the screen. Kind 2, length 0 = question (send an answer).
Never have more than 8192 screen bytes sent but not taken.

**Screen bytes** (page is 240 x 272, strips of 24 above and below)
- `R`, `H`, `S` go into a picture out of sight (memory lent by the phone, 2 x 130,560 bytes); `E` shows it in one go.
- `R x y w h` (u16 each) + coded dots, `H x y w h` the same but each coded dot stands for 2 x 2 (w, h even), `S y h n` (u16 u16 i16) rows y..y+h go up by n,
  `P x y` (u8 u16) = the pointer, drawn by the phone itself, x 255 = none; shows at once,
  `L where n text` (0 top strip, 1 bottom strip, 2 its left, 3 its right), `X` = close the app
- Dots are RGB565, row by row. For each piece: colour before = 0, the row above = 0, table seen[64] = 0.
  - 00-3F colour seen[n]; 40-7F colour before with r,g,b changed by (bits 2 each) -2..1, green twice that
  - 80-BF colour before, n+1 times; C0-DF n+1 dots like above; E0-EF +byte: 12-bit n + 33 dots like above
  - F0 + u16 colour; F8-FF + byte: 11-bit n + 65 times the colour before
  - after each code: seen[(c ^ c>>6 ^ c>>11) & 63] = c, c = last dot

## The PC side
One picture is always finished before a newer one starts. It gets about 0.33 s of link time: pieces that cost too much are sent with small colour errors, then at half size; when the page is quiet they come again exactly, also in one go. WhatsApp and Google have their own tab in the hidden browser. whatsapp.js lays WhatsApp Web out in one column (tested only on source/site/nk-whatsapp-test.html).
GOOGLE.APP and WHATSAPP.APP are WEB.APP built with another SITE number (build.sh).
Later: the microphone for voice search would need a new kind of data from phone to PC (answers are only 32 bytes).

## Trap: calls that restart the phone
Apps run in the menus' task. From there:
- start_timer 0x10394C1D, or any other call into the phone's operating system, with interrupts off stops the phone (fatal 0xB13) and it restarts. This is what Browser and iPhone did.
- 0x103913A1 (wake the Bluetooth task) stops the phone too (fatal 0x431): it sends under the Bluetooth task's number, and each task has one message place.
- The allowed way, `first_tick()` in web.c and iphone.c: put the timer on the list 0xF00DB0D8 with interrupts off (memory only), switch them on, then new_message 0x10034F1F(0x91) and send_message 0x100352D5 with from 0x91, to 0xCA, 0x9F, 0x3EDF. After that the Bluetooth task calls start_timer itself.
Tests with parts of the phone replaced did not show it. The tests in phone-browser/source/tests-whole-phone run the phone's WHOLE software with a pretend radio (paths inside: /tmp/b simulator, /tmp/v6 card).

## Sound (answer byte 30, lowest three bits = 3; 2 = the same app without sound)

- `A` n(u16) value(s16) step(u8), then n bytes: IMA ADPCM, 16000 a second, one channel, lower half first. The PC sends 512 bytes for each 64 ms, between the pieces of a picture. After two seconds of silence it sends nothing; after five the phone stops playing.
- PC: `sound.js` runs in a world of its own in each page and takes the sound of playing video and audio elements (captureStream, ScriptProcessor); `Sound.cs` packs it. The hidden browser itself stays mute.
- Phone: play-from-memory 0x103CAFAC(data, size, format 0x10 = wave, 2 = once, callback, user, volume 6, way 6); stop 0x1038A45C; state 0xF015B5F3 (0 rest, 1 plays, 2 waits, 3 and 4 record). It reads about 32 KB ahead (one second).
- The phone's note of the wave: words +8 where, +12 size, +16 how far read. The app finds it in memory by our address and size, sets "where" back by 0x10000 each time the ring ends, and keeps "size" at the end of our memory, so that the sound ends by itself when nobody looks after it.
- The simulator has no sound chip: tests-whole-phone/s3.py reads on in its place. Not proven on the real phone.

## Microphone, YouTube icon (answer byte 30, lowest three bits = 4; site 3 = YouTube) - version 8.9
- Command `M` 1 / `M` 0 (among the screen bytes): record on / off. The app uses the menu's own nk->mic, so the phone records into APPS\VOICE.WAV as ever.
- The app reads the recorder's ring as it fills: struct 0xF00C7548, +0x2C buffer, +0x30 size and +0x34 write place in 16-bit words. The first 30 words are the WAV head; then blocks of IMA ADPCM, 256 bytes = 505 numbers, 16000 a second.
- Question kind 3 (length 0) asks for the state with sound: the answer begins with 0xA6 in place of 0xA5, 32 bytes as ever, then state of the microphone (0 off, 1 on, 2 did not start), length (2 bytes), sound (up to 640 bytes). While more sound waits the phone sends on without a question; with questions alone it fell behind (measured in the whole-phone simulator).
- Reusable for dictation: PC program: `link.Mic = true`, send `M 1`, `link.Heard` gets the bytes, `Mic.Take` makes 16-bit numbers at 16000 a second.
- PC program, version 5: nokia.js (WhatsApp's tab: microphone and notifications), clean.js (advertising, list of files), Ads.cs + ads.txt (a proxy rule file, served on this PC only), pictures wait 1.95 s while a page plays sound.
- The simulators have no microphone: the ring is filled by hand there (s6.py). The recorder's ring on the real phone: not yet seen.

## Whole screen, sideways (answer byte 30, lowest three bits = 5) - version 9.0
- Command `F` u8: 0 = page of 240 x 272 between the strips; 1 or 2 = the page has all 240 x 320 dots, and the pointer is drawn for a phone lying on its left (1) or right (2) side. The PC turns the pictures itself and sends everything again after it. Pointer places stay in the phone's own dots.
- The app borrows 4*240*320 + 8 + 0x18000 bytes.
- PC program, version 6: `Turn`, `Sideways`, `Soft` in Main.cs; clean.js finds the video in every frame (`nkVideo`, `nkFill`, `nkEmpty`, `nkPlay`, `nkSeek`). Frames from other sites have their own browser session (`Frames`, `Spots` in Browser.cs).
- Chrome traps: (1) with a device scale other than 1, a frame from another site is laid out in a wrong size: then the page is drawn at scale 1 and made smaller in Picture.cs; (2) a screenshot that is being taken puts the old page size back when it ends: wait for it before a new size.
- play.js, in the page: shows players outside the page (WhatsApp's voice messages) and WebAudio to sound.js.
- Clean.cs: the microphone's sound without rumble and hiss, knocks softer. Tuned on two real recordings; noise there was -57 dBFS, knocks reached full scale.
- Chrome trap (3): Target.setAutoAttach with waitForDebuggerOnStart stops the workers of a page for good, even with a filter for frames only. WhatsApp then stays on its loading page (real phone, 26 Dec, 21:17). Test: t_work.py.

## Calls, Gmail, Instagram, JPEG-like pictures (answer byte 30, lowest three bits = 6, or 7 when FILM.BIN is there) - version 9.1
- Site number: bits 3-4 of byte 30 and byte 31 = 0x5A | site >> 2 (4 Gmail, 5 Instagram; the older apps always send 0x5A).
- The phone can't play and record at once: its gate 0x1038CDC4 refuses when the state 0xF015B5F3 is 3 or 4, and behind it the media task refuses too (0x1033AD4C, callback -9001). Recording stops the playing. So a call takes turns: Call.cs listens for the caller's voice and sends `M 2` (play instead of recording) or `M 1`. Turning over took about 0.3 s in the whole-phone simulator.
- Microphone state in the 0xA6 answers: 0 off, 1 records, 2 can't, 3 plays instead with a short delay, 4 the same with the long delay.
- Shorter delay: play-from-memory always reads 32 KB ahead. In a call the app plays 16 kHz in two channels (64 KB/s), so that is half a second. If the read place does not move for one second it goes back to the usual form. 32 kHz, two channels ran dry.
- The light: with the screen light off the phone's timers wait. While sound plays or records the app calls light_on(1) 0x103A5C11 every 4 s.
- Command `J` q u8, n u16, then n bytes: first row of tiles (u8), a map of the 30 tiles of two rows (4 bytes, low bit first), then a bit stream with JPEG's standard tables, quality q, tiles of 16 x 16 (4 Y, Cb, Cr), DC from zero in each J, highest bit first, filled up with ones. The unpacker is ARM code in APPS\WEB\FILM.BIN (source: film/), which the app loads into the lent memory; without the file the app says 6 and gets no J.
- The PC keeps an exact copy of what the phone shows: Film.cs does the same whole-number sums as film.c (44 pictures compared bit by bit).
- The app borrows 422,408 bytes.
- PC program, version 7: Call.cs (who speaks), Film.cs (packing), home.html (favourites, recent, keys), `Visited`, `StartKey` in Main.cs.
- The caller's voice was only tried with a made-up call (site/nk-call.html), not with a real one.
