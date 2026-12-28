# Installing CrossDeck

This file has the details behind the README's install steps: installing over
USB, updating a device you already flashed, a USB-locked X4 Pro, and reflashing
with no cable at all.

<<<<<<< ours
CrossDeck's releases carry images for the **Xteink X4 Pro**, the **M5Stack
PaperMono / PaperMono-Lite** and the **Seeed reTerminal Sticky**. All are
ESP32-S3. **The Sticky's is untested on real hardware**: it has only been built,
and run in the simulator. Its first release is v1.24.1. The plain X4 and the X3 are
ESP32-C3: these binaries are not for them, and flashing one there is a
=======
Everything here is for the **Xteink X4 Pro**, **Seeed reTerminal Sticky**,
**M5Stack PaperMono / PaperMono-Lite** and, where it says so, the **BOOX Picco**
and the **EEGO Reader A4 / A4 Lite**.
All are ESP32-S3. The plain X4 and the X3 are
ESP32-C3, these binaries are not for them, and flashing one there is a
>>>>>>> theirs
cross-chip flash. Install [CrossPoint](https://crosspointreader.com/) on those
instead: it is excellent, and it is what this is built on. CrossDeck's code
also builds for the BOOX Picco, but its releases do not include that image;
[CrossPlay's releases](https://github.com/ma-r-s/crossplay/releases) do.

Between the supported devices the firmware protects you. Every image carries
its board name and both updaters refuse an image built for another board.

You do not need to have installed CrossPoint first.

## By hand, over USB

1. Download your device's full image from the
   [releases page](https://github.com/dreamwa11/crossdeck/releases):
   `crossdeck-<version>-x4pro-full.bin` for the X4 Pro,
   `crossdeck-<version>-papermono-full.bin` for PaperMono / Lite or
   `crossdeck-<version>-sticky-full.bin` for the Sticky. Each is the
   whole firmware: second-stage bootloader at `0x0`, partition table at
   `0x8000`, application at `0x10000`, in one file.
2. Plug the device into a computer with a USB-C cable that carries data (a
   charge-only cable shows no device), and wake it.
3. Install [esptool](https://github.com/espressif/esptool) if you have not
   (`pip install esptool`, same on Windows, macOS and Linux) and run the line
   for your device:

   ```bash
   esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossdeck-<version>-x4pro-full.bin
   ```

   ```bash
   esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossdeck-<version>-papermono-full.bin
   ```

<<<<<<< ours
   ```bash
   esptool.py --chip esp32s3 --baud 460800 write_flash 0x0 crossdeck-<version>-sticky-full.bin
   ```
=======
For PaperMono / Lite, use:

```bash
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossplay-<version>-papermono-full.bin
```

To enter its download mode, hold the power button for about two seconds until
the red LED flashes, then release it. If it does not restart after flashing, double-click the power button to turn
it off, then press it once to start. PaperMono and Lite use the same image; the Lite omits NFC and LoRa,
which CrossPlay does not use. See [PaperMono support](papermono.md) for build and
hardware verification details.

### EEGO Reader A4 / A4 Lite

Experimental, and untested on hardware by anyone working on CrossPlay; see
[EEGO Reader A4 support](eego.md). Back up the reader's own firmware once and
keep the file, since it is the only way back to the maker's software:

```bash
esptool.py --chip esp32s3 --baud 921600 read_flash 0x0 0x1000000 eego-a4-stock.bin
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 crossplay-<version>-eego_a4-full.bin
```

Both models take the same image. After that it updates like the X4 Pro, from
`firmware-eego_a4.bin`, as in [Updating an install you already have](#updating-an-install-you-already-have).

### BOOX Picco

Experimental, and untested on hardware by anyone working on CrossPlay; see
[BOOX Picco support](picco.md) for what is and is not known.

The Picco keeps its maker's bootloader, partition table, NVS and `safeboot`
recovery partition, so nothing above applies to it: there is no full image and
no write at `0x0`. Its file in each release is `firmware-picco.bin`, and it goes
at `0xE0000`, the one app slot, and nowhere else. Read the whole flash first and
keep the file; it is the only copy of the vendor's partitions you will have:

```bash
esptool.py --chip esp32s3 read_flash 0 0x1000000 picco-stock.bin
```
>>>>>>> theirs

   esptool finds the port on its own; if it picks the wrong one, add
   `--port /dev/cu.usbmodemXXXX` (macOS), `--port /dev/ttyACM0` (Linux) or
   `--port COM5` (Windows) after `esptool.py`.

To put a PaperMono into download mode, hold the power button for about two
seconds until the red LED flashes, then release it. If it does not restart
after flashing, double-click the power button to turn it off, then press it
once to start. PaperMono and Lite use the same image; the Lite omits NFC and
LoRa, which CrossDeck does not use. See [PaperMono support](papermono.md) for
build and hardware verification details.

### reTerminal Sticky

Untested on real hardware. This comes from CrossPlay's notes on the same board:

- The Sticky has a USB-to-serial chip (a CH343) between the cable and the
  processor. It needs no download mode, and esptool resets it by itself. It can
  drop data above 460800 baud on a Mac, which is why its line is slower. If a
  Windows computer shows no COM port, install WCH's CH343 driver.
- If CrossDeck does not start afterwards, press the reset button with a pin or a
  paperclip: the small hole on the bottom, first on the left. If the screen still
  does not change, hold the Confirm/Power key until it does.
- The third key is Confirm and Power in one: a click confirms, a hold sleeps.
  There is no Home key, so Home is a swipe up from the bottom edge, as on the
  PaperMono. There is no frontlight.
- The margins the case covers have not been measured, so a pixel or two may hide
  at the edges.

If a flash goes wrong, [fix-bricked-xteink.md](fix-bricked-xteink.md) is the
way back.

## Updating an install you already have

The release also carries application-only images: `firmware-x4pro.bin` for
the X4 Pro, `firmware-papermono.bin` for PaperMono / Lite and
`firmware-sticky.bin` for the Sticky.
Use the file for your device. Updating needs no cable: **Settings > System > Check
for Updates** fetches it over Wi-Fi, or copy it onto the SD card and choose it
under **Settings > System > SD Card Firmware Update**. The Wi-Fi updater looks
for that exact filename in each release, so do not rename the assets.

`-full.bin` is for the USB install only. Do not hand it to the on-device
updater: that would be writing a bootloader into a slot meant for the
application.

**Do not follow the install steps on the v1.0.0 or v1.0.1 release pages.** Those
two releases published the application image alone and told you to write it to
`0x0`, which on an ESP32-S3 is where the second-stage bootloader lives. Every
release since publishes a `-full.bin`, and the steps above are the current ones.

**A device first installed before v1.5.3 has smaller firmware slots, and may
refuse the update.** The partition table is written by a USB flash and never by
an update over the air, so those devices keep 6.25MB slots for life while newer
installs get 7.94MB. Whether a given release still fits the smaller slot
changes release to release, and [open-items.md](open-items.md) carries the
current measurement rather than this file. When it does not fit, the device
says so and stops before erasing anything. The remedy is one USB flash using
the steps above, which rewrites the table and moves the device to the larger
slots permanently.

## A USB-locked X4 Pro

Some X4 Pros sold through third-party stores (AliExpress among them) ship
with USB flashing locked. `esptool` cannot reach one: the device never shows
up as a serial port. Units bought from xteink.com are not locked.

**CrossDeck does not fit one today.** A locked unit can only be updated over
the air or from the SD card, and neither rewrites the partition table, so it
keeps the 6.25MB application slots that stock CrossPoint uses (`0x640000` in
CrossPoint's `partitions.csv`). CrossDeck's `firmware-x4pro.bin` is about
7.6MB (7,569,504 bytes at v1.18.0), so the updater stops with **Firmware too
large for partition** before it erases anything. Nothing is lost, but nothing
is installed either. Until a release fits in 6.25MB, a locked X4 Pro cannot run
CrossDeck.

The route below is how a locked unit gets CrossPlay or another smaller
firmware, reported by a user on
[issue #206](https://github.com/ma-r-s/crossplay/issues/206) (2026-09-23). It
applies to CrossDeck too, if a release ever fits in the smaller slot:

1. Install stock CrossPoint with the
   [Xteink Unlocker](https://crosspointreader.com/unlocker), which delivers
   it through the device's own update mechanism over Wi-Fi. Use CrossPoint's
   stable release.
2. Download CrossDeck's **`firmware-x4pro.bin`** from the
   [releases page](https://github.com/dreamwa11/crossdeck/releases). The
   app-only file: not the `-full.bin`.
3. Copy it to the root of the SD card, then on the device:
   **Settings > System > SD Card Firmware Update**, and pick it.

From then on **Settings > System > Check for Updates** works over Wi-Fi like on any
other unit, and the same SD Card Firmware Update screen takes CrossPoint's
own `firmware.bin` if you ever want to go back.

What the updater's refusals mean, on CrossPoint and on CrossDeck alike:

- **Invalid firmware file**: the file is not an application image. The
  `-full.bin`, a download that stopped early, or a file that was renamed
  from something else. Download the app-only file again.
- **Firmware is for a different device**: for example, the
  PaperMono's `firmware-papermono.bin` on an X4 Pro.
- **Firmware too large for partition**: the device's partition table has
  smaller application slots than the image needs (CrossPlay's `firmware.bin`
  passed 6.25MB at v1.12.51). A USB flash would rewrite the table, and on a
  USB-locked unit that is the one thing nobody can do, so that release does
  not fit that device.

Read CrossPoint's own warning before you start: the unlock tool officially
supports only CrossPoint and CrossInk, and a USB-locked device has no way
back except over the air or from the card. CrossDeck keeps both doors open
(the update check and the SD updater are CrossPoint's), but a firmware that
loses them would be the end of the road on that unit.

## Reflashing without a cable

**Settings > System > Developer Mode** turns any device into one you can flash
over Wi-Fi, including a device that has only ever run shipped releases: it is a
setting, not a build flag. Pair once with the six-digit code the screen shows,
then every flash after that is one command.

```bash
./scripts_local/wifi-flash.sh --pair 123456
./scripts_local/wifi-flash.sh
./scripts_local/wifi-flash.sh --disable
```

It is off until you turn it on, it says on the panel that the device will not
sleep while it is on, and `--disable` closes it again. It also serves the last
panic, its backtrace and the log lines from before the reset at
`GET /api/dev/crash`, which otherwise needs a cable to read. A device in a
multiplayer match is off Wi-Fi and cannot be flashed.

[developer-mode.md](developer-mode.md) has the rest, including what protects
it.

## What a flash does not touch

Flashing replaces the firmware, not the SD card. Your library, your reading
positions and your fonts are files on that card and are left alone. Installing
stock CrossPoint over the top puts the device back where it was, which makes
this cheap to try.
