# Flashing the Sticky

This guide explains how to back up everything on your reTerminal Sticky, flash this firmware over USB, and go back to what you had.

Flashing can't leave the Sticky unusable. The ESP32-S3 starts its USB download mode from code in ROM, which flashing never overwrites, so you can always replace a bad build with the backup you make below.

## What you need

- A USB-C cable that supports data, not only charging.
- A microSD card reader for your Mac. You can also copy the card over the Sticky's File Transfer, but a reader is faster.
- This repository's tools. From the repository folder, run once:

```bash
/opt/homebrew/bin/python3.14 -m venv .venv
```

```bash
.venv/bin/pip install platformio esptool -r requirements.txt
```

PlatformIO does not support Python 3.15 yet, which is why the command uses 3.14.

## 1. Back up the microSD card

The card has your books, reading progress and settings, in the hidden `.crosspoint` folder. Turn the Sticky off, take the card out and put it in your Mac.

To find the card's name, run:

```bash
ls /Volumes
```

Then copy everything, hidden folders included, replacing `STICKY` with that name:

```bash
mkdir -p ~/sticky-backup/sd && rsync -a --progress /Volumes/STICKY/ ~/sticky-backup/sd/
```

Eject the card and put it back in the Sticky.

## 2. Connect the Sticky

Connect it to your Mac over USB, then press and hold **Power** until the screen wakes. With older firmware, the Sticky stays in charging standby when USB is connected, until you press **Power**. This firmware turns it on as soon as USB is connected.

To find its port, run:

```bash
ls /dev/cu.usbmodem*
```

It shows one name, such as `/dev/cu.usbmodem1101`. The commands below call it `PORT`, so set it once in your terminal:

```bash
PORT=/dev/cu.usbmodem1101
```

To check that esptool can reach the chip, run:

```bash
.venv/bin/esptool --chip esp32s3 --port $PORT flash-id
```

Note the `Detected flash size` line, because the backup has to read all of it. Our Sticky reports `32MB`, even though the build only uses the first 16 MB. If it can't connect, unplug the cable, plug it back in and try again. [@loitq07](https://github.com/loitq07)'s and CrossPlay's guides flash the Sticky over USB with no button presses, and neither documents a button combination for it. If it still fails, stop here rather than trying combinations from other devices' guides.

## 3. Back up the flash

This saves the whole chip: the firmware you have now, its settings and your saved Wi-Fi networks. For 32 MB it takes about 50 minutes. Faster speeds such as `--baud 921600` stop partway through with "Serial data stream stopped", so the command uses the default speed.

```bash
mkdir -p ~/sticky-backup && .venv/bin/esptool --chip esp32s3 --port $PORT read-flash 0x0 0x2000000 ~/sticky-backup/flash-32mb.bin
```

If `flash-id` reported `16MB`, use `0x1000000` instead of `0x2000000`, and name the file `flash-16mb.bin`.

To confirm the backup is complete, run:

```bash
ls -l ~/sticky-backup/flash-32mb.bin
```

The size should be exactly `33554432` (or `16777216` for 16 MB). Don't continue until it is.

## 4. Build the firmware

```bash
.venv/bin/pio run -e gh_release_sticky
```

The first build downloads the toolchain and takes several minutes. It writes `.pio/build/gh_release_sticky/firmware.factory.bin`, which includes the bootloader, the partition table and the firmware.

## 5. Flash it

```bash
.venv/bin/esptool --chip esp32s3 --port $PORT --baud 921600 write-flash 0x0 .pio/build/gh_release_sticky/firmware.factory.bin
```

Then clear the crash log region, so a crash report from the old firmware is not read by the new one:

```bash
.venv/bin/esptool --chip esp32s3 --port $PORT --baud 921600 erase-region 0xff0000 0x10000
```

Press and hold **Power** to start it. If it does not start, double-click **Power** to turn it off, then press it once.

## After flashing: hardware checklist

Go through each item and note anything that does not work. These are the parts where the Sticky differs from the X4 Pro that CrossNext was built for.

- [ ] The screen draws cleanly, with no shifted or mirrored image.
- [ ] Taps register where you tap, in every corner.
- [ ] All three buttons work, including going back.
- [ ] The Power button puts the Sticky to sleep and wakes it.
- [ ] The Sticky powers off and on again.
- [ ] The battery level shows and goes up while charging.
- [ ] Wi-Fi connects, and File Transfer opens.
- [ ] Books on the microSD card open, and your reading progress is there.
- [ ] Settings has no frontlight controls that do nothing.
- [ ] The interface can be switched to Spanish in Settings > System > Language.
- [ ] Home menu changes you make (renaming or hiding items) are kept after leaving Settings and after a restart.

If Settings > System > Home Menu says it could not save your changes, the card still has the home menu from [@loitq07](https://github.com/loitq07)'s firmware, which uses a newer format this firmware won't overwrite. Delete `/.crosspoint/home-menu-a.bin` and `/.crosspoint/home-menu-b.bin` from the card. The home menu goes back to its default order once, and your changes are saved from then on.

## Updating later without USB

Once this firmware is installed, later builds of it can be installed from the microSD card, because they use the same partition table:

1. Copy `.pio/build/gh_release_sticky/firmware.bin` to the card. Use `firmware.bin`, not `firmware.factory.bin`.
2. Open **Settings > System > Update firmware** and choose it.

The updater checks that the image is for this board and fits its slot before it writes anything. If it does not install the update, flash over USB as in step 5.

## Game and app resources

Reading Adventure, PET and The Intercept need artwork that isn't part of the firmware. Without it, they show a screen that asks for `CrossNext-Resources.zip`. The Sticky can't download or extract it, so you prepare the card on your Mac.

1. Download [CrossNext-Resources.zip](https://github.com/manuelx900/CrossNext/releases/download/2.1.0/CrossNext-Resources.zip) from the [CrossNext 2.1.0 release](https://github.com/manuelx900/CrossNext/releases/tag/2.1.0). It is about 190 MB, and about 410 MB once extracted.
2. Double-click it to extract it. The Sticky can't read the zip itself, so only the extracted folders go on the card.
3. Turn the Sticky off, take the card out and put it in your Mac.
4. Copy these three folders from the extracted `apps` folder into the `apps` folder at the top of the card, creating `apps` if it is not there:
   - `intercept`
   - `pet-v2`
   - `reading-adventure-v2`

   Copy each folder whole. If the card already has a folder with the same name, delete it first, because the zip's own notes say not to mix old and new files.
5. Put the card back in the Sticky and turn it on.

The card should end up with `/apps/intercept/graphics.bin`, `/apps/pet-v2/graphics.bin` and `/apps/reading-adventure-v2/graphics.bin`, among other files. Those are the paths the firmware reads.

The zip also has three optional folders. Each one goes at the top of the card, whole, replacing an older copy:

- `fonts`: 15 reading font families.
- `dictionaries`: English and Spanish definitions, and translations between English and Spanish, French, German and Portuguese.
- `languages`: interface languages other than English and Spanish, which are already built into the firmware.

The `.txt` and `.json` files at the top of the zip are notes and licenses, and the Sticky doesn't need them.

If you used [@loitq07](https://github.com/loitq07)'s firmware before, `apps` and `games` on the card may also have [@loitq07](https://github.com/loitq07)'s `.elf` apps. They're built for [@loitq07](https://github.com/loitq07)'s firmware and can't open here, so this firmware hides them. To free the space, delete them from a computer, and download apps and games in **Settings > Connectivity > App Store** instead.

You can also copy the folders over the Sticky's File Transfer, but a card reader is much faster for this many files.

## Going back to your previous firmware

With the Sticky connected as in step 2, write the backup over the whole chip:

```bash
.venv/bin/esptool --chip esp32s3 --port $PORT --baud 921600 write-flash 0x0 ~/sticky-backup/flash-32mb.bin
```

To restore the card too, put it in your Mac and run, replacing `STICKY` with its name:

```bash
rsync -a --delete --progress ~/sticky-backup/sd/ /Volumes/STICKY/
```

`--delete` removes anything on the card that is not in the backup, so the card ends up exactly as it was.
