# Diary of the way through the iPhone

What it is and how it works: [docs/INTERNET.md](../../docs/INTERNET.md). This is the notebook from building it, for anybody who fights with Safari's engine too.

- `Nokia/` is the script for the app Scripting. `parts.py` puts `page.js`, `engine.html` and the others into `Nokia/parts.ts`, `codec.src.js` becomes `codec.ts`. To install: run `parts.py`, zip `Nokia` as `Nokia.scripting` and open it on the iPhone.
- The phone's side is in [phone/internet](../../phone/internet): `app` = the web apps, `road` = `ROAD.BIN`, `iphone-app` = `IPHONE.APP`.
- `test/` runs it in Chrome and WebKit. The test films are not included, they are made with ffmpeg.

- `for-the-phone/APPS`: files for the Nokia's card. New: WEB/ROAD.BIN, the second way, over the iPhone's Bluetooth hotspot. All six web apps and IPHONE.APP belong together with it (same note in the phone's memory, PIPE_MAGIC 0x3242494E).
- The Nokia calls all paired devices as before (PC). When none answers it tries the iPhone: PAN/BNEP, DHCP, TCP 172.20.10.1:1082, the same protocol as the PC (docs/formats/INTERNET-PROTOCOL.md). At most 7000 bytes on their way: the ring in the app has 8192.
- Tests: iphone-program/test/t.py (Chrome, or WEBKIT=1 for Safari's engine), all.py (everything over a pretend hotspot), ui.sh (the page on the iPhone), nokia/road/t_road.py (11 situations), nokia/r1.py (the whole phone).
- 1.3 (27 Dec, 03:00): sound on the Nokia, voice messages, calls that take turns, advertising. In iphone-program/: sound.js (WebKit has no captureStream, and gives silence for MediaSource and .m3u8 players, WebKit bugs 266922 and 180696; so the sound is read from the same pieces, unpacked with decodeAudioData and sent 1.95 s ahead), mic.js (Mic.cs + Clean.cs, same numbers), ads.js (list as hashes), Nokia/sound.ts (Call.cs, Sound.cs). Tests: snd.mjs, sndwk.mjs, ads.mjs, t.py tube, late, mic, call (media made with ffmpeg, commands not kept).
- ROAD.BIN of 1.3 sends the microphone (question 3, answers A6) and tries a device without PC program at once (iPhone first in the list: 1.7 s instead of 8.4 s in the simulator). The program 1.3 also works with the older ROAD.BIN, only without microphone.
- IPHONE.APP of 1.3 shows a list: Bluetooth, hotspot, Nokia program, internet.
- 1.4 (27 Dec, 04:10), after my test (videos black on the Nokia and heard on the iPhone; WhatsApp's code typed in, but WhatsApp kept loading):
  - film.js: takeSnapshot leaves videos out (WebKit bugs 280824, 198107, open). Each video is drawn on a canvas over it, and a playing one is sent directly as JPEG (about 10 a second in tests). Names: A1 to A3 = drawn (3 methods), B = from another server, only over snapshots, H = by hls.js (vendor/, Apache 2.0), X = fault. The Nokia shows the name for a moment, the iPhone's top line keeps it.
  - sound.js: on the iPhone only ManagedMediaSource exists and its functions sit further down the chain, so 1.3 would have missed YouTube's sound. The iPhone is silent from the start while a Nokia is connected.
  - WhatsApp: link.js says how far the sign-in is. A quiet tone (AVPlayer with mixWithOthers, and one in the page) should keep app and page awake while I am in WhatsApp; NOT provable without the iPhone. If it was stopped all the same, the iPhone says for how many seconds.
  - The Nokia's green key (code 9) shows or hides the page on the iPhone.
  - Tests: films.sh, link.mjs (stops the browser for some seconds), fit.mjs, list.mjs; iphone.js makes Chrome behave like the iPhone. webkit.mjs needs Xvfb.
- Whole-phone simulator: stops now and then at pc 102bcf9a, same place and registers as with 9.1 before ROAD.BIN existed.
- Not known before the test on the real phones: YouTube's and WhatsApp's real players inside Scripting, if WhatsApp Web offers calls to Safari, sound of protected films (not possible), speed.
- 1.5 (27 Dec, 16:26), after my test of 1.4 (all works; own voice messages static, others hear me 1.5 s late in calls, video a bit noisy, battery 55 to 31 % in 20 min, sometimes no sound until reload, arrow runs away). Only the iPhone's script changed, nothing for the card. All simulated:
  - mic.js: WhatsApp's voice recorder uses a context at the iPhone's own speed, calls one at 16000. A stream between contexts of different speed most likely gives the static in Safari (not reproducible in WebKitGTK, so not proven). Now createMediaStreamSource of our stream gives a node in the page's own context, fed directly and sample-exact. In calls a small store (0.12 s, grows only after gaps, pauses left out when it falls behind). test/rec.mjs.
  - sound.js: one network failure or an unpacker that never answered meant no sound until a reload. Now it tries again, makes the reader anew, and as a last step reloads once at the same place. Muted YouTube films are unmuted. test/bad.mjs.
  - calm.js: takes the dancing noise out of films before packing (half the flicker, half the tiles). test/vq.mjs. film.js: better scaling, JPEG .92, no more pictures than the way can carry (filmGap).
  - Battery: page.js says "news" when the page changes, else a picture only every 2.5 to 5 s; media in left pages stops; slower timers without media. test/cpu.mjs: a third less work reading and watching, 10 to 3 % after leaving a film.
  - index.tsx: black layer in SwiftUI, one touch anywhere shows the page (the ring in the web view did not react); button "Make the screen black".
  - program.ts: slower arrow, stands still when the Nokia is silent for 350 ms, calm scrolling at the edge, a link within 13 dots pulls it after a longer way. The red key keeps page and place for an hour; place kept over the Start page; "Did not open. 7 again 0 Start".
  - test/users.mjs: pretend users (reader, menu, mail, feed, video, forgetful, impatient, masher = random keys); pages in test/p go to media/p.
- for-the-phone-next/APPS (27 Dec, 17:00): the six web apps with one changed text: with Bluetooth off they say "open WhatsApp again" and so on, not always "open Browser again". Found by the pretend users.
- 1.6 (27 Dec, evening,), after my test of 1.5 (YouTube cut off and small sideways, address bar goes nowhere, history gone, iPhone very hot with videos). Only the iPhone's script. All simulated:
  - Heat: with words over a film, a film partly covered, or sideways on YouTube, 1.4 and 1.5 photographed the whole page about 15 times a second. Now films always go directly (words are drawn into the pictures, covered edges are cut), 10 a second at most; page photos 0.2 a second. YouTube is only offered H.264. If VP9 or AV1 was part of the heat is not known; heat cannot be measured here.
  - YouTube sideways: its page arranges the player again after a change of size, which undid clean.js's nkFill. film.js now draws the film on a "stage" in the browser's top layer (nkStage), the page stays untouched. The devicePixelRatio trick of 1.5 is gone.
  - Address: the fault could NOT be reproduced, also not in the real WebKit. program.ts opening(): loadURL, after 5.5 s location.href from the page, then a new web view, then the reason in words. The typed text is read by the program (typed()), not sent by the page. inactiveSchedulingPolicy is "none" again, as in 1.4.
  - History: Storage belongs to one script. Lists are now also kept with { shared: true } as nokia.recent and nokia.favourites (option from memory of the docs, not checked; without it nothing breaks).
  - test/wkview.py + wkreal.mjs: the real WebKit with scripts at the document's start, messages with answers and about:blank start page (WKR=1 node users_aw.mjs program.mjs addr,stuck,yt,heat,past; needs Xvfb :77, python3.12, gir1.2-webkit2-4.1, python3-gi-cairo). yt.html = a page that behaves like YouTube's.
  - test/closeit.py: after the red key the radio link is hung up within 1 s, 9 s when the app stands still. While connected over the iPhone ROAD.BIN keeps the main light on (light_on every 4 s).

## Path names in these notes

The notes were written while working, so some names are old: `iphone-program` = this folder, `nokia/road` = `phone/internet/road`, `for-the-phone/APPS` = `card/APPS`.
