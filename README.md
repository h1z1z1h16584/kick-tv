<p align="center"><img src="../docs/icon.png" width="96" alt="Light Kick TV icon"></p>

# Light Kick TV for PlayStation 5

[![PS5 build](https://github.com/mahmutisik/light-kick-tv/actions/workflows/ps5.yml/badge.svg)](https://github.com/mahmutisik/light-kick-tv/actions/workflows/ps5.yml)

The TV app's interface, rebuilt as a **native PS5 homebrew title** in C++20:
the same screens in the same layout, drawn with OpenGL-free CPU rasterisation
into `sceVideoOut`, driven by the DualSense, talking to Kick's public endpoints
through the console's own HTTPS, and keeping every language of the TV app.

It is a separate program from the Tizen app in `../app`; both live in this
repository because they are one product.

> **Unofficial.** Not affiliated with, endorsed by or sponsored by Kick, Sony
> Interactive Entertainment or Samsung. Kick's public endpoints are
> undocumented and may change.

## Where this build stands

This is the first pass: **browsing and the app shell are done; video decoding
is the next step.** The player screen opens a stream, resolves Kick's HLS
master playlist and lists its real qualities, and says so on screen — but it
does not decode the picture yet.

Working:

- **Home**: followed channels that are live, "Continue watching", recently
  watched channels, and the live stream grid (24 per page, "more" at the end)
- **Stream filter**: any combination of the 9 interface languages, Recommended
  or Most viewers; nothing reloads until Apply
- **Search**: the console's own keyboard, recent searches (stored on the
  console), and Kick's results — games/categories above channels
- **Games & categories**: every category, most watched first, and one
  category's live streams in the chosen languages
- **Channel page**: picture, followers and live state, "Watch live", Follow,
  and the two lists — past broadcasts (with resume points, watched marks and
  "New" ages) and clips
- **Settings**: interface language, followed channels with Remove, About
- **Storage** on the console: follows, resume points, recent searches,
  Continue watching, language and filter — `/data/light-kick-tv/store.txt`,
  rewritten after each change
- **Nine interface languages** ported from the TV app's own text table:
  Türkçe, English, Español, Português, Deutsch, Français, Русский, Polski,
  Italiano
- **Networking off the drawing thread**: one worker thread does every request;
  results are applied on the frame loop, so the interface never waits on Kick

Not in this build (each is a separate step, in this order):

1. **Video decoding** — FFmpeg for the HLS container plus the console's own
   H.264 decoder (`sceVideodec2`) into `sceVideoOut`; the playlist and quality
   plumbing it needs is already in `src/player.cpp`
2. **Live chat** — the TV app reads Kick's Pusher feed; a WebSocket client and
   the chat column come with the player work
3. **Seeking, rewind-to-live, resume playback** — they need the player first
4. **Arabic** — its script needs an Arabic font and shaping, neither of which
   this build carries; the other nine languages are complete

## Two things to know before it can be called finished

- **The console's HTTPS may refuse public sites.** The transport is the system
  `sceHttp`/`sceSsl` pair (the same calls and option flags the kit's
  hardware-tested update check uses). The kit notes that this stack fails with
  `0x8095f00c` on public HTTPS sites once an app is elevated; if that happens
  here, the fix is the kit's other path — libcurl with its own CA bundle — and
  `src/net.cpp` is the only file that changes. An error note in the app now ends
  with the reason it got (`HTTPS error 0x8095f00c`), so a failure is readable on
  the console instead of a bare "could not load".
- **Nothing here has been run on a PS5 yet.** The screens, the text fitting, the
  JSON reading against real Kick answers and the client code are checked as far
  as a computer can check them (see below); linking the title, the console's
  video output, the DualSense and the network need the console and the SDK's
  clang, which this build environment does not have.

## Requirements

- A PS5 that already runs homebrew, with a way to start payloads and to put
  apps on the home screen (for example
  [Payload Manager](https://github.com/itsPLK/ps5-payload-manager),
  [ShadowMountPlus](https://github.com/drakmor/ShadowMountPlus) and
  [ftpsrv](https://github.com/ps5-payload-dev/ftpsrv))
- A Linux or WSL computer with `clang-18`, `lld-18`, `make`, `ninja`,
  `python3`, `curl` and `unzip`
- The [PS5 payload SDK](https://github.com/ps5-payload-dev/sdk/releases)
  (`ps5-payload-sdk.zip`, unzipped; point `PS5_PAYLOAD_SDK` at it)

## Build

```sh
ps5/build.sh                      # -> ps5/build/ps5/PPSA99101/ and .zip
ps5/build.sh deploy 192.168.0.42  # also copies it to /data/homebrew over FTP
```

The build uses the [ps5-native-app-boilerplate](https://github.com/blackbearreloaded/ps5-native-app-boilerplate)
kit vendored in `vendor/kit` (it links the title, builds the runtime shim and
packages the folder), and the public payload SDK. The first build downloads and
compiles its own dependencies into `build/kit-work/.deps`, which is ignored.

Install: extract the ZIP's folder into `/data/homebrew` on the console;
ShadowMountPlus then shows **Light Kick TV** on the home screen.

**Or let GitHub build it.** Every push that touches `ps5/` (and every pull
request, or a manual run with *Run workflow*) goes through
[`.github/workflows/ps5.yml`](../.github/workflows/ps5.yml): Ubuntu 24.04
installs clang-18/lld-18/llvm-18, ccache and ninja, downloads the pinned SDK
(cached per version), runs `ps5/build.sh`, and attaches the result to the run as
the **light-kick-tv-ps5** artifact — `PPSA99101.zip` plus its `.sha256`, the same
files a local build produces. When a run fails, its `ps5/build/` output is kept
as **ps5-build-log** to see where it stopped.

What has been checked without a console: the whole app compiles and links for
PC and renders every screen (the preview below), the JSON reader parses real
answers from all six endpoints the app uses, and the fields it reads match what
the live API returns today — including `followers_count`, which Kick sends as a
string. The console-only code in `net.cpp` was read against the kit's
equivalent, not run.

## Look at the screens without a console

The preview compiles the same drawing code for the computer and writes each
screen as a PNG — no console, no controller, no network (it fills the screens
with sample data):

```sh
ps5/tools/preview.sh              # -> ps5/build/preview/*.png
```

It needs only `g++` (or `clang++`) and `make`; `tools/ppm2png.py` converts the
renderer's PPM output with nothing but Python's standard library.

## Controls

| Where | Button | Action |
|---|---|---|
| Everywhere | D-pad / left stick | Move the focus (nearest item in that direction) |
| Everywhere | Cross | Select |
| Everywhere | Circle | Back |
| Home | Triangle | Open the stream filter |
| Search | Cross on the box | The console's keyboard |
| Channel | L1 / R1 | Past broadcasts / Clips |
| Player | Triangle | Quality menu |
| Player | Circle | Leave the player |

## How it is put together

```
ps5/
  src/
    main.cpp           the console's entry point
    app.hpp/.cpp        state, the worker thread, input, screen dispatch
    chrome.cpp          the shared top bar and the stream filter layer
    ui.cpp              text fitting, pills, cards, and the focus geometry
    layout.hpp          the TV app's measurements (80 px margins, 410 px cards)
    page_home.cpp       home: followed live, continue watching, live grid
    page_search.cpp     search, recent searches, results
    page_categories.cpp categories and one category
    page_channel.cpp    channel page, past broadcasts, clips
    page_settings.cpp   language, followed channels, About
    player.cpp          stream resolution, qualities, the on-screen display
    cards.cpp           stream / broadcast / clip / category cards
    kick.cpp            Kick's endpoints (the same ones as app/js/api.js)
    net.cpp             HTTPS: sceHttp on the console, nothing on a PC
    json.cpp            a small JSON reader for Kick's answers
    i18n.cpp            the interface texts, from strings.inc
    strings.inc         generated from app/js/i18n.js (tools/gen_strings.py)
    imgs.cpp            thumbnail downloads and a bounded picture cache
    store.cpp           /data: follows, resume points, searches, settings
    screen.cpp, font.cpp, image.cpp, keyboard.cpp, pad_input.cpp
                        the kit's renderer, fonts, pictures, keyboard and input
  preview/preview.cpp   the PC preview and its sample data
  tools/                gen_strings.py, preview.sh, ppm2png.py
  vendor/kit/           ps5-native-app-boilerplate (GPL-3.0-or-later)
  sce_sys/param.json    title PPSA99101, "Light Kick TV"
```

The interface texts are not copied by hand: `tools/gen_strings.py` reads the
TV app's `app/js/i18n.js` with node and emits `src/strings.inc`, so a text
fixed in the TV app is fixed here too.

## Licence

GPL-3.0-or-later, because the app is built with and links the
ps5-native-app-boilerplate kit (GPL-3.0-or-later). The TV app in `../app` stays
MIT: nothing in this folder is needed to build it.

Bundled third-party work: the kit and its renderer (GPL-3.0-or-later, see
`vendor/kit/LICENSE`), Inter and JetBrains Mono fonts (SIL Open Font License,
see `assets/fonts/`), and stb_image / stb_truetype (public domain / MIT, see
`vendor/kit/THIRD_PARTY_NOTICES.md`).
