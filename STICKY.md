# Sticky CrossNext

This repository is [CrossNext](https://github.com/manuelx900/CrossNext) built for the **Seeed reTerminal Sticky**, plus a few apps of our own. CrossNext targets the Xteink X4 Pro, and its `sticky` build environment comes from [CrossPlay](https://github.com/ma-r-s/crossplay), which supports the Sticky officially.

**This file lists every change we make to files that come from CrossNext.** New code is in new files and folders, so most upstream updates apply without conflicts. When one does conflict, the table below says what each of our changes is for and how big it is, so you can apply it again by hand.

To flash the firmware, see [Flashing the Sticky](docs/flashing-sticky.md).

## Remotes

| Remote | Repository | Used for |
| --- | --- | --- |
| `origin` | `jahirfiquitiva/sticky-crossnext` | This firmware |
| `upstream` | `manuelx900/CrossNext` | The base we rebase onto |
| `loitq07` | `loitq07/CrossNext-for-Sticky` | Reference for Sticky fixes we may port |
| `crossplay` | `ma-r-s/crossplay` | Reference, and the target for app pull requests |

To add them to a fresh clone of `origin`:

```bash
git remote add upstream https://github.com/manuelx900/CrossNext.git
git remote add loitq07 https://github.com/loitq07/CrossNext-for-Sticky.git
git remote add crossplay https://github.com/ma-r-s/crossplay.git
```

### Where each remote is

- **CrossNext:** we are based on [CrossNext 2.1.0](https://github.com/manuelx900/CrossNext/commit/395b54d1), released on 2026-11-24 (`upstream/xteink` at `395b54d1`).
- **loitq07:** we have reviewed every release up to [v2.2.7](https://github.com/loitq07/CrossNext-for-Sticky/releases/tag/v2.2.7) (`451d622f`). From v2.1.7 to v2.2.7 we took the fallback font fix and missing punctuation (v2.2.2), Hide Home text (v2.1.7) and tap zones for EPUB books (v2.2.4 and v2.2.5). We left out the dot clock sleep screen, the temperature unit, the redrawn icons, interface fonts from the microSD card, book hiding, the formatted README viewer, the Ignore touch tile shown over every book, the Vietnamese accent redraw, and the swipe-up menu fix, which our build does not need because it has no edge-swipe indicator. The next review starts after v2.2.7.

## Updating to a new CrossNext release

Our changes are a short list of commits on top of `upstream/xteink`. Updating applies them again on top of the new release:

```bash
git fetch upstream
git rebase upstream/xteink
```

If a commit conflicts, the table below says what that change is for. Resolve it, then run `git rebase --continue`.

After the rebase:

1. Check that every file in the table still has our change. A rebase can finish with no conflicts and still lose a change, if CrossNext deleted the lines around it.
2. Run the host tests for our apps: `sh host-tests/homeassistant/run.sh`.
3. Set `revision` in the `[sticky]` section of `platformio.ini` back to 1, so the version reads `<new CrossNext version>-sticky.1`.
4. Build: `.venv/bin/pio run -e gh_release_sticky`.
5. Flash it and run the hardware checklist in [Flashing the Sticky](docs/flashing-sticky.md#after-flashing-hardware-checklist).
6. Push with `git push --force-with-lease origin main`, because the rebase rewrote our commits.

## Versioning

The firmware version is CrossNext's version followed by our release number, such as `2.1.0-sticky.1`. Our number is `revision` in the `[sticky]` section of `platformio.ini`. Raise it by 1 for each release of ours, then push a tag with the same version, such as `v2.1.0-sticky.2`, to create the draft release. The Sticky and X4 Pro builds both use it, and the updater offers a release with a higher revision.

## Changes to upstream files

| File | Change | Size |
| --- | --- | --- |
| `LICENSE` | Adds a copyright line for Sticky CrossNext's own code, under the same MIT license | 1 line |
| `src/apps_local/Shelf.h/.cpp`, `platformio.ini` | Adds Home Assistant to the Apps folder, labeled with its translated title, and CrossNext's Trivia, Insider and Forehead to the Games folder. Insider is labeled "Insider / Secret Keeper", PocketPlay's name for the same game. Trivia and Insider are no longer left out of the build. Downloaded apps are listed after the built-in rows of Games and Apps, with the title they set when they have one, so the folders are built at runtime from the fixed table, and `shelf::refresh()` lists them again after an install or delete | 6 rows + a registry block |
| `src/activities/settings/SettingsActivity.h/.cpp` | The Sticky build adds an App Store row after Plugins in Connectivity | A few lines |
| `src/apps_local/ui/SettingsRowIcon.h` | Key Sound gets the speaker icon, and Quiet hours CrossNext's moon, instead of Controls' hand. Ignore touch gets CrossNext's Touch icon instead of the padlock, as [@loitq07](https://github.com/loitq07) does | 1 include + 2 cases, 1 line removed |
| `src/apps_local/ui/SettingsHome.h`, `src/activities/settings/SettingsActivity.cpp` | Appearance is the first row on the Settings screen instead of the last | 3 lists + 2 lines |
| `src/apps_local/tools/PresentationSettingsActivity.cpp` | The per-item font list shows only the built-in rows, because downloaded apps have no font key | 1 line |
| `src/activities/plugins/PluginCatalogActivity.cpp`, `src/activities/util/DetailsActivity.h/.cpp`, `src/apps_local/plugins/PluginDetailsScreen.h` | An item's details screen shows no Install button when the item is installed and up to date, and Details only when the description is cut off | A few lines each |
| `src/activities/plugins/PluginCatalogActivity.h/.cpp` | Adds an `App` origin, so Back from a catalog that **Get apps and games** opened returns to the App Store instead of Home or the plugin list. A `download.track_files` option shows an item as Installed when its file is already downloaded. With `download.version_marker`, it reads the file's version after that marker and shows Update available when the catalog's version is newer. `download.track_dirs` lists the folders to look for the file in, because downloaded games are moved to `/games`. Plugins leaves out the Sticky apps catalog, which only the App Store opens | A few lines |
| `src/util/MenuFontStyle.h` | Adds the `"HOME ASSISTANT"`, `"TRIVIA"`, `"INSIDER"` and `"FOREHEAD"` menu font keys at the end of `kItemKeys`, because every built-in shelf item needs one. It goes last so saved per-item font choices keep their positions | 4 keys |
| `lib/I18n/translations/english.yaml`, `lib/I18n/translations/spanish.yaml` | The Home Assistant app's strings, appended at the end of each file | Appended lines |
| `lib/I18n/translations/*.yaml` | `STR_CROSSNEXT` reads "Sticky CrossNext" in every language, the name on the boot screen, the sleep screen and About | 1 line each |
| `src/activities/reader/EpubReaderActivity.cpp`, `src/activities/reader/EpubReaderMenuActivity.cpp`, `src/apps_local/readertext/ReaderTextSheet.h`, `ReaderTextSheetImpl.h` | The power button's reader menu and the swipe-up menu's More tab group their options, most used first. The menu goes from where you are in the book to bookmarks and quotes, looking things up, syncing, how the page looks, the book itself, and Go Home last. More starts the same way, ends its first page with syncing, and leaves Go Home to the bottom button. More's rows pick their icon by action through `listIcon`, so the icons match when the sync rows are not shown | Rows reordered, 1 callback |
| `src/apps_local/readertext/ReaderTextSheetImpl.h` | Inside a book, the swipe-up menu's bottom button becomes Go Home next to Done, as in [@loitq07](https://github.com/loitq07)'s build. The standalone Text settings screen keeps Done alone | Bottom button block |
| `src/apps_local/readertext/ReaderTextSheet.h` | Adds the `GoHome = 90` control value for the Go Home button | 1 value |
| `src/activities/reader/EpubReaderActivity.cpp`, `XtcReaderActivity.cpp` | Go home on `Event::Row` with `readertext::GoHome` from the swipe-up menu. XTC saves progress first | 1 block each |
| `src/activities/reader/EpubReaderActivity.cpp`, `XtcReaderActivity.cpp`, `ReaderUtils.h` | Text anti-aliasing runs only on screens that support gray overlays. Images and 2-bit XTC pages use the 4-gray waveform on screens without them, such as the SSD2677, as [@loitq07](https://github.com/loitq07) does. A page whose grayscale pass cannot start still shows in black and white, and the overlay waits for the refresh to finish before its baseline is set again | A few blocks |
| `lib/Epub/Epub.cpp`, `lib/Epub/Epub/Section.cpp`, `src/apps_local/bookprep/BookPreparation.h/.cpp`, `src/activities/reader/EpubReaderActivity.cpp`, `host-tests/bookprep/` | Book indexing fixes from [@loitq07](https://github.com/loitq07)'s v2.1.1. A CSS file that is too large no longer marks the CSS cache as partial, so the book is not indexed again on every open. A prepared layout that cannot be used is deleted instead of blocking the chapter. One chapter, image or cover that fails no longer fails the whole book, and library indexing writes the same ready stamp as opening a book. A page already indexed shows right away while the rest of its chapter is indexed | A few blocks each |
| `src/main.cpp` | Calls `filetimestamps::begin()` right after `halClock.begin()`, so files on the card get the real date instead of January 1 of the build year | 1 include + 1 line |
| `lib/hal/HalPowerManager.cpp` | `startDeepSleep()` waits for the power key to be released and settle before turning off the power latches, as [@loitq07](https://github.com/loitq07) does. Otherwise turning the Sticky off can restart it | 1 block |
| `freeink-sdk/libs/hardware/InputManager/src/InputManager.cpp` | `pollGt911()` reads the GT911 home key bit only on boards with a home key, as [@loitq07](https://github.com/loitq07) does. The Sticky has none, so the bit can no longer count as activity and keep it awake | 1 block |
| `src/main.cpp` | The Sticky joins the devices that stay awake after a USB-powered boot, as [@loitq07](https://github.com/loitq07) does | 1 condition + comment |
| `freeink-sdk/libs/display/FreeInkDisplay/src/bus/EpdBus.cpp`, `freeink-sdk/libs/hardware/BoardConfig/include/BoardConfig.h`, `src/activities/plugins/PluginCatalogActivity.cpp` | The screen bus starts without a hardware CS and runs at 10 MHz on the Sticky, and the plugin catalog closes its browsing connection before a download, as [@loitq07](https://github.com/loitq07) does. Large downloads froze the bus the SD card shares with the screen | A few lines each |
| `src/main.cpp`, `src/activities/ActivityManager.h/.cpp`, `src/activities/boot_sleep/SleepActivity.h/.cpp` | Power off from the power menu shows a "Power off" screen instead of the sleep screen, skips Quick Resume and shows the boot screen on the next start, as [@loitq07](https://github.com/loitq07) does. The Power off screen is drawn with a full refresh, so the previous screen does not show through it later. A `/poweroff.bmp` or `/.crosspoint/poweroff.bmp` on the card replaces that screen, through the same `renderBitmapFile()` that loads `/sleep.bmp` | A few lines each |
| `src/MappedInputManager.cpp`, `src/activities/ActivityManager.cpp` | Swiping down from the top edge opens quick settings on touch boards too, as [@loitq07](https://github.com/loitq07) does. Upstream opens it only on boards with a frontlight, which the Sticky does not have | A few lines each |
| `src/apps_local/ui/QuickAction.h`, `QuickSettingsScreen.h`, `src/apps_local/tools/QuickSettingsConfigActivity.h/.cpp`, `src/activities/util/FrontlightPanelActivity.h/.cpp`, `src/activities/ActivityManager.h/.cpp`, `src/CrossPointSettings.cpp` | Quick settings can have Home, Settings, None or Power menu tiles, appended after upstream's so saved tiles keep their values. Power menu opens `PowerMenuActivity`, the menu a long press on the power button shows. Light and Warmth are left out on boards without a front light, Home is left out on the Home screen, and the remaining tiles stay centered. When the panel would show nothing, swiping down does not open it. Tile labels use sentence case, so Night mode and Tilt page turn have their own strings | A few lines each |
| `src/activities/boot_sleep/BootActivity.cpp`, `SleepActivity.cpp` | The boot and sleep screens draw the Sticky CrossNext logo instead of CrossNext's | A few lines each |
| `platformio.ini` | Adds a `[sticky]` section with our release number, and the Sticky builds append it to CrossNext's version | 1 section + 2 lines |
| `THIRD-PARTY-NOTICES.md` | Credits [@loitq07](https://github.com/loitq07)'s SSD2677 screen driver, footnote popup and tilt icon | 1 entry |
| `platformio.ini`, `THIRD-PARTY-NOTICES.md` | The Sticky build fetches Espressif's ELF loader 2.1.0, which runs apps downloaded to the card, with the switches it is built with, and compiles the bundled apps before the firmware | A few lines each |
| `freeink-sdk/libs/hardware/XteinkDetect/src/XteinkDetect.cpp`, `freeink-sdk/libs/hardware/BoardConfig/include/BoardConfig.h`, `freeink-sdk/libs/display/FreeInkDisplay/src/FreeInkDisplay.cpp`, `lib/hal/HalDisplay.h/.cpp`, `src/activities/boot_sleep/SleepActivity.cpp`, `src/activities/util/BmpViewerActivity.cpp`, `src/activities/settings/AboutActivity.cpp` | Newer Sticky units carry an SSD2677 screen controller. The firmware reads its chip id at boot and selects the SSD2677 driver for it, as [@loitq07](https://github.com/loitq07) does, and grayscale images and About treat it like the SSD1677. On a wake from sleep, the check releases the hold on the screen's power pin first, and keeps the SSD2677 found before sleep when the screen does not answer, as [@loitq07](https://github.com/loitq07) does in v2.1.6 | A few lines each |
| `freeink-sdk/libs/hardware/Buzzer/` (`Buzzer.h/.cpp`), `platformio.ini`, `lib/hal/HalPowerManager.cpp`, `src/CrossPointSettings.h`, `src/SettingsList.cpp`, `src/activities/settings/SettingsActivity.h/.cpp`, `src/activities/util/IntervalSelectionActivity.h/.cpp`, `src/HapticFeedback.h`, `src/MappedInputManager.h/.cpp`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | Key sounds, like [@loitq07](https://github.com/loitq07)'s, with a volume of Off or 10% to 100% in **Settings > Controls > Key Sound**, set on the same slider as **Time to Sleep**. Off by default, and each change plays a sample click. Taps on the header's Back arrow click too. Quiet hours turn the sound off between a start and an end time, set on one screen from a single Controls row | A few lines each |
| `src/CrossPointSettings.h`, `src/SettingsList.cpp`, `src/activities/settings/SettingsActivity.cpp`, `src/apps_local/ui/SettingsRowIcon.h`, `lib/I18n/translations/english.yaml`, `spanish.yaml`, `src/activities/boot_sleep/SleepActivity.cpp`, `src/activities/util/BmpViewerActivity.cpp`, `src/activities/ActivityManager.cpp`, `src/activities/home/HomeActivity.h/.cpp`, `src/activities/UiListActivity.h/.cpp` | Adds **Clean screen refresh** under Display, on the Sticky only and off by default, from [@loitq07](https://github.com/loitq07)'s v2.1.4. With it on, sleep screens use a full refresh, images use a half refresh, and a full refresh cleans the screen before a gray image. Home and lists use a half refresh when they open, after an overlay such as quick settings, and on a new shelf page or carousel book | A few lines each |
| `src/apps_local/ui/QuickAction.h`, `src/apps_local/ui/QuickSettingsScreen.h`, `src/apps_local/ui/SettingsOptionIcons.h`, `src/apps_local/tools/QuickSettingsConfigActivity.cpp`, `src/activities/util/FrontlightPanelActivity.cpp` | Adds a **Tilt page turn** quick settings tile, shown when the tilt sensor is found, that turns tilt page turn on in its Normal direction or off. Its icon is from [@loitq07](https://github.com/loitq07), with a slash over it while tilt page turn is off. The Ignore touch tile shows CrossNext's Touch icon instead of the padlock, with the same slash and checked while the screen ignores touch. The tile is saved after None, and the tile picker lists None last | A few lines each, and the icon |
| `src/activities/reader/EpubReaderActivity.h/.cpp`, `test/CMakeLists.txt`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | A footnote link, or the Links and footnotes entry with one footnote on the page, opens the note in a popup over the page, with **Show in book** to jump to it, as [@loitq07](https://github.com/loitq07) does in v2.1.2. A link the popup cannot show still jumps into the book | About 100 lines |
| `src/MappedInputManager.h/.cpp`, `src/main.cpp`, `src/SettingsList.cpp`, `src/CrossPointSettings.cpp`, `src/activities/settings/SettingsActivity.cpp`, `src/activities/util/FrontlightPanelActivity.h/.cpp`, `src/activities/util/ConfirmationActivity.h/.cpp`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | The touchscreen lock works on the Sticky, as [@loitq07](https://github.com/loitq07) does in v2.1.6. Holding both side keys for 1 second locks or unlocks it, with a rising or falling chime, and neither key repeats while both are held. We call it **Ignore touch**, so the English and Spanish texts of upstream's Lock screen tile and touchscreen lock row are renamed. Turning it on from Settings or the tile first explains how to use touch again, and a restart also turns touch back on | A few lines each |
| `src/network/ReleaseSources.h`, `src/network/FirmwareBoardTag.h`, `src/network/OtaUpdater.cpp`, `platformio.ini` | The release builds for the Sticky and the X4 Pro check our releases for updates, through `STICKY_RELEASE_SOURCE` and an overridable `CROSSPOINT_RELEASE_ASSET`, so CrossNext's defaults and their host test stay as they are. The X4 Pro asks for `firmware-x4pro.bin` and uses our version, and the updater also compares our revision | A guard each, 1 line in `OtaUpdater.cpp`, a few flags |
| `lib/KOReaderSync/KOReaderSyncClient.h/.cpp`, `lib/KOReaderSync/KOReaderCredentialStore.h/.cpp`, `src/activities/settings/KOReaderSettingsActivity.h/.cpp`, `src/SettingsList.cpp`, `src/apps_local/reading/ReadingProgressSync.cpp`, `src/main.cpp`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | Progress uploads name the device "Sticky CrossNext", or the **Device Name** set in KOReader sync settings, and send `sticky-` plus `mdnsName()` (for example `sticky-crossnext-a1b2c3`) as the device id, so the sync server, and Hardcover through it, can tell each unit apart | A few lines each |
| `src/activities/reader/KOReaderSyncActivity.cpp` | The rich position and book metadata of an upload are added by `progresssync::addUploadDetails()`, so the upload on sleep sends the same details | 1 call instead of about 45 lines |
| `src/main.cpp`, `src/activities/reader/EpubReaderActivity.h/.cpp`, `lib/KOReaderSync/KOReaderCredentialStore.h/.cpp`, `src/activities/settings/KOReaderSettingsActivity.h/.cpp`, `src/SettingsList.cpp`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | **Sync on sleep** in KOReader sync settings, off by default, uploads the reading position before the Sticky sleeps, only when the server has none or the Sticky is further ahead. It uses the same sleep popup, Wi-Fi connection and battery check as BookOrbit's sync on sleep, and the popup now says "Syncing progress…" for both | A few lines each |
| `src/main.cpp` | The timezone is applied right after the settings load, and `crash_report.txt` is written after it, so the report's file date is in local time instead of UTC | 2 calls moved |
| `src/activities/plugins/PluginCatalogActivity.h/.cpp`, `src/activities/plugins/PluginCatalogPaging.h`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | A catalog paged on the device, such as the App Store's, shows "Page 2 of 4" under its Previous and Next Page rows. `PageWindow::seen()` gives the row count its two passes already make | A few lines each |
| `platformio.ini` | Runs `scripts/patch_arduino_dns_lock.py` before every build | 1 line |
| `lib/GfxRenderer/FontFallback.h`, `host-tests/font-fallback/test_fallback.cpp` | A line moves to a fallback face when that face leaves fewer of its characters undrawn, as [@loitq07](https://github.com/loitq07) does in v2.2.2. Before, any character the fallback lacked kept the line on a face that lacked more | 1 block + 1 test |
| `src/apps_local/ui/fonts/toybox_10.h`, `toybox_14.h`, `toybox_20.h`, `toybox_30.h`, `host-tests/font-fallback/test_fallback.cpp` | Each size of the Toybox pixel font gets the punctuation it lacked, appended by `tools_local/toybox/extend_punctuation.py`, so labels using it stay in the pixel font | Appended glyphs |
| `src/CrossPointSettings.h`, `src/SettingsList.cpp`, `src/activities/settings/SettingsActivity.cpp`, `src/apps_local/home/HomeScreen.h/.cpp`, `src/apps_local/home/HomeDashboardUi.cpp`, `lib/I18n/translations/english.yaml`, `spanish.yaml` | Adds **Hide Home text** under Interface, off by default, from [@loitq07](https://github.com/loitq07)'s v2.1.7. On the Carousel and Carousel 2 layouts it hides the book title, author and menu labels, and makes the covers and icons bigger | A few lines each |
| `src/CrossPointSettings.h/.cpp`, `src/activities/reader/EpubReaderActivity.cpp` | With tap zones on, a tap on an EPUB page runs the action of its area in the 3x3 grid, as [@loitq07](https://github.com/loitq07) does in v2.2.4. Bookmark, Contents, Dictionary, Save clipping and Go Home run through `onReaderMenuConfirm()`, the same code the reader menu uses. Swipes keep following the page turn gestures, and XTC books keep the plain tap areas | A few lines each |
| `src/activities/settings/SettingsActivity.h/.cpp`, `src/apps_local/ui/SettingsRowIcon.h` | **Settings > Controls** gets a **Tap zones** row on touch boards while touch controls are on, with CrossNext's Touch icon. It opens the tap zones screen | A few lines |

## Our own files

| Path | What it is |
| --- | --- |
| `STICKY.md` | This file |
| `src/network/StickyVersion.h` | Compares the revision in versions such as `2.1.0-sticky.2`, so the updater offers our next release |
| `.github/workflows/sticky-release.yml` | Pushing a tag such as `v2.1.0-sticky.2` builds the Sticky and X4 Pro firmware and creates a draft release with both, after checking the tag matches the version in `platformio.ini` |
| `.github/README.md`, `.github/images/` | The README GitHub shows for this repository, its screenshots, and the logo at its top. It is in `.github/` so CrossNext's own `README.md` stays untouched and never conflicts on a rebase |
| `docs/flashing-sticky.md` | Backing up, flashing and restoring the Sticky |
| `docs/apps/homeassistant.md` | Setting up the Home Assistant app |
| `src/apps_local/homeassistant/` | The Home Assistant app |
| `host-tests/homeassistant/` | Its host test |
| `src/images/sticky-logo.svg`, `src/images/StickyLogo128.h`, `scripts/generate_sticky_logo.py` | The Sticky CrossNext logo, and the script that turns it into the 128×128 bitmap the boot and sleep screens draw |
| `src/util/FileTimestamps.h`, `FileTimestamps.cpp` | Dates files on the card with the device's clock |
| `src/util/FileMarker.h`, `FileMarker.cpp` | Reads the text after a marker in a file, such as an app's version or type, without loading the file whole |
| `lib/hal/HalBuzzer.h` | Plays key sounds, the touchscreen lock chimes and the app alarm through the buzzer at a volume percentage |
| `src/util/KeySound.h`, `KeySound.cpp` | Silences key sounds during quiet hours, and picks the alarm volume, which plays even when key sounds are off |
| `src/images/lucide-volume-2.svg`, `src/images/StickyRowIcons.h`, `scripts/generate_sticky_row_icons.py` | The Lucide speaker icon for the Key Sound row, and the script that makes the header from it (it needs `resvg-py` in `.venv`) |
| `src/apps_local/tools/QuietHoursActivity.h`, `QuietHoursActivity.cpp` | The quiet hours screen, with on or off and the start and end times |
| `src/sticky_apps/` | Downloaded apps: the C interface apps are built against, the libc and math functions exported to them, the ELF loader, the screen that runs an app and downloads files for it after joining Wi-Fi, the sorting of apps into `/apps` and `/games` by their type, the rows the shelf lists for them, named by their optional `STICKY_APP_TITLE` or else their file name, the App Store screen that lists and deletes them, the writing of the bundled apps to `/apps`, which the App Store leaves out so they are only hidden from the shelf, and the built-in Sticky apps catalog plugin that **Get apps and games** writes to `/plugins/sticky-apps` |
| `sticky_apps_bundled/` | Apps the Sticky build includes and writes to the card, each in its own folder with its source. Instafeed (formerly Boring Feed, from sticky-crossnext-apps) is an endless feed of Game of Life boards, made to wear out the habit of swiping |
| `scripts/build_bundled_apps.py` | Compiles each app in `sticky_apps_bundled/` with the flags sticky-crossnext-apps uses, and puts the ELF files in a header in the build folder, for the Sticky build to write to the card |
| `scripts/elf_loader_manifest.py` | Gives the ELF loader the PlatformIO manifest it ships without, so only its Xtensa code is built, and patches `esp_elf_map_sym()` to check `.text` last, because its range rounded up to 4 bytes caught the first bytes of `.rodata` and apps crashed reading those strings |
| `scripts/patch_arduino_dns_lock.py` | Takes the TCP/IP lock around the DNS cache clear in the Arduino framework's `hostByName()`, as arduino-esp32 3.3.13 does, because without it the first lookup after the IP address changes could restart the device during KOReader sync. Delete it once CrossNext's platform ships 3.3.13 or later |
| `tools_local/toybox/extend_punctuation.py` | Adds the curly quotes, dashes, ellipsis, middle dot, bullet, degree, multiplication, minus, guillemets and left arrow to the Toybox pixel font where a size lacks them, drawn from the font's own ASCII glyphs as [@loitq07](https://github.com/loitq07) does in v2.2.2. Existing glyphs and metrics stay as they are |
| `src/apps_local/readertext/TouchZone.h`, `TouchZoneTap.h` | The 3x3 reader tap grid from [@loitq07](https://github.com/loitq07)'s v2.2.4: its actions, presets and saved layout, and the reading of a tap through it |
| `src/activities/settings/TouchZoneSettingsActivity.h/.cpp` | The **Tap zones** screen, adapted from [@loitq07](https://github.com/loitq07)'s: tap an area of the grid to choose its action, and the buttons under it turn the grid on or off and apply a preset |
| `freeink-sdk/libs/display/FreeInkDisplay/src/driver/Ssd2677Driver.h`, `Ssd2677Driver.cpp` | The SSD2677 screen driver, from [@loitq07](https://github.com/loitq07), without its `needsControllerIdle` override, because this firmware does not power the screen down when idle. It includes his fix for ghosting while reading from v2.1.1: the first refresh and the one after a grayscale page are full refreshes, and gray pages use the 4-gray waveform only. His ambient temperature reading is left out, because this firmware does not read the SHT40 sensor |
| `lib/Epub/Epub/FootnoteExtractor.h/.cpp`, `FootnoteHtmlExtractor.h/.cpp`, `src/activities/reader/FootnotePopupActivity.h/.cpp`, `FootnotePopupScreen.h`, `test/footnote_extractor/` | The footnote popup, from [@loitq07](https://github.com/loitq07): finds a link's note in the book, reads it as a short piece of HTML, and shows it over the page, with its test |
| `src/apps_local/ui/TouchLock.h`, `src/activities/util/TouchLockHint.h` | The Sticky's touchscreen lock, from [@loitq07](https://github.com/loitq07): the boards that offer it, the hold of both side keys that toggles it, and the dialog that explains how to unlock before locking |
| `src/activities/reader/ProgressUploadDetails.h/.cpp` | Adds the rich position and book metadata to a KOReader sync upload, for Sync Progress and the upload on sleep |
| `src/activities/reader/SleepProgressUpload.h/.cpp` | The upload to the KOReader sync server before the Sticky sleeps |

## Contributing changes back

Each of our apps is a folder of its own plus one row in the shelf, so it can be sent to CrossPlay or CrossNext as a pull request without the rest of this repository. To prepare one, branch from that project's default branch, copy the app's folder and host test, and make the changes the table above lists in their copies of those files.
