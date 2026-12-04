# Flashing the Sticky

This guide backs up everything on your reTerminal Sticky, flashes this firmware over USB, and explains how to go back to what you had.

Flashing can't brick the Sticky for good. The ESP32-S3 starts its USB download mode from code in ROM, which flashing never overwrites, so a bad build can always be replaced with the backup you make below.

## What you need

- A USB-C cable that carries data, not only charge.
- A microSD card reader for your Mac. You can also copy the card over the Sticky's File Transfer, but a reader is faster.
- This repository's tools. From the repository folder, run once:

```bash
/opt/homebrew/bin/python3.14 -m venv .venv
```

```bash
.venv/bin/pip install platformio esptool -r requirements.txt
```

PlatformIO refuses Python 3.15, which is why the command names 3.14.

## 1. Back up the microSD card

The card holds your books, reading progress and settings, in the hidden `.crosspoint` folder. Turn the Sticky off, take the card out and put it in your Mac.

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

Connect it to your Mac over USB, then press and hold **Power** until the screen wakes. After USB is connected, the Sticky sits in a charging standby until you do.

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

Note the `Detected flash size` line, because the backup has to read all of it. Our Sticky reports `32MB`, even though the build only uses the first 16 MB. If it can't connect, unplug the cable, plug it back in and try again. loitq07's and CrossPlay's guides flash the Sticky over USB with no button presses, and neither documents a button combination for it. If it still fails, stop here rather than trying combinations from other devices' guides.

## 3. Back up the flash

This saves the whole chip: the firmware you have now, its settings and your saved Wi-Fi networks. For 32 MB it takes about eight minutes.

```bash
mkdir -p ~/sticky-backup && .venv/bin/esptool --chip esp32s3 --port $PORT --baud 921600 read-flash 0x0 0x2000000 ~/sticky-backup/flash-32mb.bin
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

The first build downloads the toolchain and takes several minutes. It writes `.pio/build/gh_release_sticky/firmware.factory.bin`, which holds the bootloader, the partition table and the firmware.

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
- [ ] Touch lands where you tap, in every corner.
- [ ] All three buttons work, including going back.
- [ ] Sleep and wake from the Power button.
- [ ] Power off and power on.
- [ ] The battery level shows and goes up while charging.
- [ ] Wi-Fi connects, and File Transfer opens.
- [ ] Books on the microSD card open, and your reading progress is there.
- [ ] Settings has no frontlight controls that do nothing.
- [ ] The interface can be switched to Spanish in Settings > System > Language.
- [ ] Home menu changes you make (renaming or hiding items) are kept after leaving Settings and after a restart.

## Updating later without USB

Once this firmware is installed, later builds of it can be installed from the microSD card, because they use the same partition table:

1. Copy `.pio/build/gh_release_sticky/firmware.bin` to the card. Use `firmware.bin`, not `firmware.factory.bin`.
2. Open **Settings > System > Update firmware** and choose it.

The updater checks that the image is for this board and fits its slot before it writes anything. If it refuses, flash over USB as in step 5.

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
