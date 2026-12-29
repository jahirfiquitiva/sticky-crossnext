# <img src="images/banner-logo.svg" alt="Sticky CrossNext" width="456">

The newest CrossNext for your reTerminal Sticky, with Home Assistant and apps you can download.

Sticky CrossNext is [CrossNext](https://github.com/manuelx900/CrossNext) 2.1.0 built for the **Seeed reTerminal Sticky** (ESP32-S3, 480×800 e-ink, touch). It keeps everything CrossNext has: the EPUB and XTC reader, the library, reading statistics, study tools, apps and games. On top of that, it adds features made for the Sticky. It is free and open source, under the MIT license.

I made Sticky CrossNext for my own Sticky, and it is what runs on it.

Much of what makes it work well on the Sticky comes from [CrossNext for Sticky](https://github.com/loitq07/CrossNext-for-Sticky) by [@loitq07](https://github.com/loitq07), the first CrossNext build for this device. The SSD2677 screen driver is his code, and each feature below that was rebuilt here after his firmware says so.

## Why Sticky CrossNext

- **The newest CrossNext.** It is built on CrossNext 2.1.0, with BookOrbit catalog browsing and reading position sync, and every fix up to that release.
- **Your home on your desk.** Turn your lights and switches on and off from the Sticky with the Home Assistant app, with no cloud account.
- **Apps when you want them.** Download apps and games made for the Sticky from the App Store, such as Weather, and see when one has an update. Each one shows its own icon and credits its creator.
- **Made for the Sticky.** Key sounds, tap zones, quick settings you can choose, Go Home while reading, support for newer Sticky screens, and correct dates on the files you save. Several of these come from [@loitq07](https://github.com/loitq07)'s build, and each one is marked below.
- **Every change is public.** Each change to a CrossNext file is listed in [STICKY.md](../STICKY.md), so you can see exactly what differs from CrossNext, and a new CrossNext release can reach the Sticky with little work.
- **Safe to try.** [Flashing the Sticky](../docs/flashing-sticky.md) starts with a full backup of your Sticky, and one command puts your previous firmware back. Your books, reading progress and settings on the microSD card stay where they are.

## What it adds

### Apps

- **Home Assistant**: control up to six lights, switches and groups from your Home Assistant server, over your home Wi-Fi.
  - Tap a tile to turn it on or off.
  - Long-press a light that dims to set its brightness in steps of 5%.
  - Tap a group, such as a power strip, to control each of its members.
  - Turn to the second page to control a media player, such as Spotify: see the song, skip, pause, change the volume and choose the speaker.
  - See [the Home Assistant guide](../docs/apps/homeassistant.md) to set it up and create its access token.

  <p>
    <img src="images/home-assistant-tiles.jpeg" alt="Home Assistant tiles for power strips and lights, with each light's brightness" width="200">
    <img src="images/home-assistant-group.jpeg" alt="The outlets of a power strip, with All on and All off" width="200">
    <img src="images/home-assistant-brightness.jpeg" alt="A light's brightness at 5%, with minus and plus buttons" width="200">
  </p>

- **Instafeed**: an endless feed of Game of Life boards, to wear out the habit of swiping. It shows a new feed every time you open it, and you can hide it from **Apps** like any other built-in app.

  <img src="images/instafeed.jpeg" alt="Instafeed, with a post of a Game of Life board, its likes and its caption" width="200">

- **App Store**: apps and games made for the Sticky by other people, downloaded from the [Sticky apps catalog](https://github.com/jahirfiquitiva/sticky-crossnext-apps) instead of built into the firmware.
  - Open **Settings > Connectivity > App Store** and tap **Get apps and games** to browse the catalog and download one.
  - Downloaded games show in **Games** and downloaded apps in **Apps**, after the built-in ones, sorted by their type as [@loitq07](https://github.com/loitq07)'s App Store does.
  - Downloaded apps and games show their own icon in **Games** and **Apps**, and leaving one goes back to the page it was on.
  - Downloaded apps can fetch from the internet, and open the Wi-Fi picker when they need it. **Weather** uses it to show the current weather and a five-day forecast for the city you choose, from [Open-Meteo](https://open-meteo.com).
  - The catalog shows which ones you already have, and which ones have an update.
  - Tap an app in the App Store to delete it.
  - The catalog's README credits each app's creator. Most of the apps were chosen from the ones [@loitq07](https://github.com/loitq07)'s App Store offers.

  <p>
    <img src="images/apps-shelf.jpeg" alt="Apps, listing Calendar, Clock, Home Assistant, Decision picker, Handwriting pad, Instafeed and Timer, each with its icon" width="200">
    <img src="images/weather.jpeg" alt="Weather, with the current temperature, partly cloudy, and the forecast for the next days" width="200">
    <img src="images/apps-store.jpeg" alt="The apps catalog, listing Tower of Hanoi and Tic-Tac-Toe as installed and other games with their version" width="200">
  </p>

### Controls

- **Key sounds**, from [@loitq07](https://github.com/loitq07): a click from the buzzer on every key press and tap, including the header's Back arrow. Off by default.
- **Quiet hours**: key sounds turn off between a start and an end time you choose, such as overnight.
- **Quick settings**: swipe down from the top edge to open them, as in [@loitq07](https://github.com/loitq07)'s build.
  - Each tile can be **Home**, **Settings**, **Tilt page turn**, **Power menu** or **None**, along with CrossNext's own tiles.
  - The **Power menu** tile opens the same menu as a long press on the power button: Sleep, Power off and Restart.
  - The **Tilt page turn** tile turns on or off turning pages by tilting the Sticky. Its icon is from [@loitq07](https://github.com/loitq07)'s build.
  - Light and Warmth are hidden, because the Sticky has no front light, and Home is hidden on the Home screen.
  - If every tile is set to None, swiping down does nothing.

  <p>
    <img src="images/home.jpeg" alt="Home, with the book being read and its progress" width="200">
    <img src="images/quick-settings.jpeg" alt="Quick settings open over Home, with Night Mode, Settings and Lock screen tiles" width="200">
  </p>

- **Tap zones**, from [@loitq07](https://github.com/loitq07): choose what a tap does in each of 9 areas of an EPUB page, with presets for one-handed reading, in **Settings > Controls > Tap zones**. Swipes still turn pages.
- **Bigger text**, from [@loitq07](https://github.com/loitq07): 20 and 24 pt reading sizes, for vector fonts and microSD fonts that include them.
- **Highlight in one gesture**, from [@loitq07](https://github.com/loitq07): hold a word, drag over the text and lift your finger to save the highlight. Off by default.
- **Ignore touch**, from [@loitq07](https://github.com/loitq07): the screen ignores touch and the buttons keep working. Turn it on with the **Ignore touch** quick settings tile or **Settings > Controls > Ignore touch**. To use touch again, hold both side buttons for 1 second, or restart the Sticky.
- **Go Home while reading**, from [@loitq07](https://github.com/loitq07): swipe up from the bottom edge, and **Go Home** is next to **Done**. It is also the first row of the **More** tab.

### Reading and display

- **Footnotes in a popup**, from [@loitq07](https://github.com/loitq07): tap a footnote link, and its note opens over the page. **Show in book** jumps to the note in the book.
- **Zoom into book images**: hold a JPEG or PNG image in an EPUB to open it on its own, then zoom in, drag to move around it, or rotate it.
- **Clean screen refresh**, from [@loitq07](https://github.com/loitq07): Home, lists, images and sleep screens use cleaner refreshes, so less of the previous screen shows through. The screen flashes more and uses more battery, so it's off by default.
- **All books in the library**: the **All** tab lists every book on the microSD card by title, including the ones you haven't opened yet. The button at the top right changes it to a grid of covers. New books on the card are found when you open the library.
- **Hide Home text**, from [@loitq07](https://github.com/loitq07): Carousel and Carousel 2 can hide the book title, author and menu labels, to show bigger covers and icons.
- **Reader menu in groups**: the menu the power button opens while reading lists its options in groups, from moving around the book to tools for the book, with Go Home always last. The **More** tab in the swipe-up menu uses the same order.
- **Sync on sleep**: uploads your reading position before the Sticky sleeps, only when the server has none or the Sticky is further ahead, so a position from another device is never undone. Off by default.
- **Faster wake**: the Sticky no longer reads every downloaded app each time it wakes, and it shows "Waking up..." over the sleep image while it loads. The more apps you have, the more time it saves.
- **Device name for progress sync**: uploads name the device "Sticky CrossNext", or the **Device Name** you set, with an ID unique to each Sticky, so the sync server and Hardcover can tell your devices apart.

### Games

- **Trivia, Insider and Forehead**: CrossNext's own party and quiz games, which CrossNext leaves out of its builds, are in **Games**. Insider is labeled **Insider / Secret Keeper**, because PocketPlay's Secret Keeper is the same game.

### Fixes

These fixes come from [@loitq07](https://github.com/loitq07)'s build:

- **Newer screens**: Sticky units with an SSD2677 screen controller work, as well as those with an SSD1677. The driver is [@loitq07](https://github.com/loitq07)'s code, including his fixes for ghosting while reading and for the screen freezing after sleep. On those screens, text is drawn without anti-aliasing.
- **Powering off**: turning the Sticky off shows a Power off screen, and it no longer restarts right after. To show your own image instead, copy it to the root of the microSD card as `poweroff.bmp`. It's separate from the sleep screen images.
- **Auto-sleep**: the Sticky has no home key, so the touch controller's home key signal can no longer keep it awake.
- **Book indexing**: a chapter, image or cover that fails no longer fails the whole book, and books with a large CSS file are no longer indexed again every time they open.
- **USB**: the Sticky stays on when it starts with USB connected.
- **Downloads**: large downloads no longer freeze the screen and the microSD card.
- **Fallback fonts**: a line of text moves to the fallback font that leaves fewer characters undrawn.

These come from [CrossPoint](https://github.com/crosspoint-reader/crosspoint-reader) 2.1.0:

- **Line breaks**: headings are not hyphenated, and punctuation stays on the same line as the em dash before it. Chapters that are already indexed keep their line breaks.
- **Shaded boxes**: boxes with a gray background keep it when text anti-aliasing is on.
- **TXT and Markdown**: files with invalid UTF-8 open.
- **Book percentages**: Home and the library show them sooner, because the whole book is no longer loaded for them.
- **WebDAV**: protected folders can't be listed.

These are new in Sticky CrossNext:

- **Progressive JPEG images**: maps and other images saved this way were drawn at 1/8 of their size, so their text was blurry. They're now drawn with enough detail for the screen. Each JPEG image in a book is prepared again the first time you see it.
- **Drop caps**: pages with a drop cap load with every font and size.
- **File dates**: files saved to the card get the device's date and time, instead of January 1.
- **Progress sync**: syncing your reading progress no longer restarts the Sticky after its IP address changes, fixed the same way as in [arduino-esp32 3.3.13](https://github.com/espressif/arduino-esp32/pull/13092).

### Look

- **Its own name and logo** on the boot screen and the sleep screen, and its name in **About**, in every language.

### Guides

- **For the Sticky**: backing up, flashing, restoring, installing the game and app resources, and setting up Home Assistant.

## Settings

| What | Where |
| --- | --- |
| Key sound volume, Off or 10% to 100% | **Settings > Controls > Key Sound** |
| Key sound quiet hours | **Settings > Controls > Quiet hours** |
| Tap zones | **Settings > Controls > Tap zones** |
| Highlight in one gesture | **Settings > Controls > Highlight in one gesture** |
| Ignore touch | **Settings > Controls > Ignore touch** |
| Quick settings tiles | **Settings > Display > Quick settings** |
| Clean screen refresh | **Settings > Display > Clean screen refresh** |
| Hide Home text | **Settings > Display > Hide Home text** |
| Sync on sleep and the device name for progress sync | **Settings > Connectivity > CrossPoint Sync** |
| Home Assistant server and access token | `/homeassistant/config.json` on the microSD card |
| Home Assistant tiles | The settings icon at the top right of the app |
| Home Assistant media player | The settings icon at the top right of the app's second page |
| Downloading and deleting apps and games | **Settings > Connectivity > App Store** |

Everything else comes from CrossNext as it is, so CrossNext's [documentation](../docs/README.md) applies.

## Install

Read [Flashing the Sticky](../docs/flashing-sticky.md) before you start. It has each step with the exact commands:

1. Back up the microSD card and the whole flash, so you can always go back to the firmware you have now.
2. Download `sticky-crossnext-<version>-factory.bin` from the [latest release](https://github.com/jahirfiquitiva/sticky-crossnext/releases/latest), or build the firmware yourself.
3. Flash it over USB.
4. Go through the hardware checklist.
5. Install the [game and app resources](../docs/flashing-sticky.md#game-and-app-resources) if you want Reading Adventure, PET or The Intercept.

Once this firmware is installed, later releases can be installed over Wi-Fi with **Settings > System > Check for Updates**, or from the microSD card with **Settings > System > Update firmware**, using the release's `firmware-sticky.bin` or `firmware.bin` from your own build.

Each release also has an X4 Pro build, `sticky-crossnext-<version>-x4pro-factory.bin` and `firmware-x4pro.bin`. It has never been tested on an X4 Pro, so please back up its flash and microSD card first.

## Build from source

You need Python 3.14, because PlatformIO does not support 3.15 yet. From the repository folder, set up the tools once:

```bash
/opt/homebrew/bin/python3.14 -m venv .venv
```

```bash
.venv/bin/pip install platformio esptool -r requirements.txt
```

Then build:

```bash
.venv/bin/pio run -e gh_release_sticky
```

The first build downloads the toolchain and takes several minutes. It writes two files to `.pio/build/gh_release_sticky/`:

| File | What it is for |
| --- | --- |
| `firmware.factory.bin` | Flashing over USB at address `0x0`. It includes the bootloader and the partition table. |
| `firmware.bin` | Updating from the microSD card, once this firmware is installed. |

To flash the build over USB, see [Flashing the Sticky](../docs/flashing-sticky.md#5-flash-it).

To run the Home Assistant app's tests on your computer, run:

```bash
sh host-tests/homeassistant/run.sh
```

## Keeping up with CrossNext

This firmware is a short list of commits on top of CrossNext. Our own code is in new files, and every change to a CrossNext file is listed in [STICKY.md](../STICKY.md), with the steps to update to a new CrossNext release.

## Thanks

Sticky CrossNext exists because of these projects and the people behind them:

- **[CrossNext](https://github.com/manuelx900/CrossNext)** by [manuelx900](https://github.com/manuelx900): the firmware this one is built from, with its reader, apps, games and study tools.
- **[CrossNext for Sticky](https://github.com/loitq07/CrossNext-for-Sticky)** by [@loitq07](https://github.com/loitq07): the first CrossNext build for the Sticky, and the reference for how it should behave on this device. The SSD2677 screen driver and the footnote popup are his code. Key sounds, tap zones, Hide Home text, Go Home while reading, quick settings on the Sticky, clean screen refresh, the fallback font choice, the power, USB and download fixes, and sorting downloaded apps by type were rebuilt after his firmware, and [STICKY.md](../STICKY.md) marks each of those changes.
- **[CrossPlay](https://github.com/ma-r-s/crossplay)** by [ma-r-s](https://github.com/ma-r-s): the apps and games foundation, and the Sticky build environment that CrossNext inherits.
- **[CrossPoint Reader](https://github.com/crosspoint-reader/crosspoint-reader)**: the open-source e-reader firmware underneath all of them.
- **[CrossInk](https://github.com/uxjulia/CrossInk)** by [uxjulia](https://github.com/uxjulia): the design reference for CrossNext's interface, and the source of its optional Bitter and Lexend Deca fonts.
- **[CrossDiTo](https://github.com/dito94/CrossDiTo)** by [dito94](https://github.com/dito94): a reference for CrossNext's firmware optimizations, and help with them.
- **[VCodex](https://github.com/franssjz/cpr-vcodex)** by [franssjz](https://github.com/franssjz): the reference for CrossNext's reading statistics and vocabulary.
- **[Seeed Studio](https://www.seeedstudio.com)**: the reTerminal Sticky hardware and the FreeInk SDK, included in [`freeink-sdk/`](../freeink-sdk).
- **[Home Assistant](https://www.home-assistant.io)**: the home automation platform the Home Assistant app connects to.
- **[ESP-IDF ELF Loader](https://components.espressif.com/components/espressif/elf_loader)** by [Espressif](https://www.espressif.com): loads the downloaded apps from the SD card.

## Feedback

If Sticky CrossNext works well on your Sticky, please star this repository, so other Sticky owners can find it. Ideas and bug reports are welcome too: please [open an issue](https://github.com/jahirfiquitiva/sticky-crossnext/issues).

## License

MIT, the same as CrossNext, CrossPlay and CrossPoint. See [LICENSE](../LICENSE) and [THIRD-PARTY-NOTICES.md](../THIRD-PARTY-NOTICES.md) for the work by others that is included in the firmware.
