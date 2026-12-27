# Internet over Bluetooth

The phone knows Bluetooth only for headsets and for sending files. It has no network profile and no browser that works. So a stronger computer opens the website, and the phone shows it.

```
 way 1   Nokia  ── Bluetooth serial link (RFCOMM) ──  PC: hidden browser
 way 2   Nokia  ── iPhone's hotspot over Bluetooth ──  iPhone: script with a web view
              PAN / BNEP, DHCP, TCP/IP written for this
```

Both speak the same [protocol](formats/INTERNET-PROTOCOL.md). The phone decides by itself: first it calls the PC, and if nobody answers, the iPhone.

## Through the PC: [internet/pc](../internet/pc)

A C# program, started by a PowerShell script, with nothing to install. It opens the Edge or Chrome that is there without a window, drives it through the DevTools protocol, takes pictures of the page and sends what changed.

- **Pictures:** a lossless codec for text and flat areas, a JPEG-like one for photos and video. The phone's side of it is ARM code in [film.c](../phone/internet/film/film.c). The PC computes exactly what the phone shows, so only differences travel.
- **Sound:** 16 kHz ADPCM, taken out of the page and played in step with the picture.
- **WhatsApp:** the page is rearranged into one narrow column. Voice messages are recorded with the Nokia's microphone, and hiss and knocks are taken out.
- **Calls** take turns, like a walkie-talkie. [Why](PROBLEMS.md#the-phone-cant-listen-and-talk-at-once).
- **Keys:** arrows move a pointer, number keys type, `#` turns the picture sideways over the whole screen.

Start `internet/pc/START.cmd`, open Browser on the phone, done. `SIGN IN.cmd` opens a normal window for signing in once. The sign-ins stay in the folder `browser-data` on your PC. Never share that folder.

### Advertising

The program can block a list of advertising servers. The list I use is made from EasyList and AdAway and is not included because of its licence. To use one, save it as `internet/pc/program/ads.txt`, one server name per line. Without the file nothing is blocked.

## Through the iPhone: [internet/iphone](../internet/iphone)

An iPhone lets no app offer a Bluetooth serial link. But it offers its hotspot over Bluetooth. So the Nokia became a network device: [road/](../phone/internet/road) is a complete small network stack for it, from BNEP over DHCP and ARP to TCP, in 8 KB.

On the iPhone a TypeScript program runs in Scripting, an app from the App Store that runs scripts (the free version is enough). It opens a web view, does what the PC does, and answers on port 1082. The iPhone's screen goes black meanwhile, and everything is controlled from the Nokia.

[NOTES.md](../internet/iphone/NOTES.md) is the diary of that part, version by version, with all the traps of Safari's engine.

## Privacy

Websites, chats and sign-ins stay between the phone and your own PC or iPhone. No server of mine or of anybody else is in between. The logs hold times and speeds, no addresses and no texts.
