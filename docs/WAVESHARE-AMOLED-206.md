# Waveshare ESP32-S3-Touch-AMOLED-2.06

Dragon Detector **0.14.13** integrates the native rectangular UI with the complete
shared application in the dedicated `waveshare_206` build.

The clock-first interface and media controls below are in the next update under
development; they are not part of the published 0.14.13 package.

## Hardware and application

The board has a 410 × 502 CO5300 AMOLED, FT3168 touch, 32 MB flash, 8 MB octal
PSRAM, AXP2101 power management, PCF85063 RTC, ES8311 speaker output and a
microSD slot. The display runs at native resolution. The radar field, clock face, menus, node screens and badge canvas use the
full rectangle, with no circular display mask. Portrait and landscape layouts
use the rotated display bounds. Theme colors are retained; analog and digital
clock faces use a rectangular composition instead of the round-board dials.
Themed radar sweeps and clock hands retain their artwork. Clocks fill the screen
without footer buttons. Logos, chapter marks and themed hands use the native
rectangle, with separate portrait and landscape layouts.
Badge Studio produces native 410 × 502 images for this profile.
Theme Studio remains for the existing round profiles; editing and installing
personal themes for rectangular displays is deferred.

The full application includes radar detection, themes, personal badge,
clocks, stopwatch and locksport timing, Wi-Fi and Bluetooth security tools,
BLE Lab and GATT tools, recipes, Biscuit/JCMK node modes, and USB HID/BadUSB.
It uses the same engines as the other full ESP32-S3 profiles; the display
layout does not replace or disable those features.
MicroSD holds supported logs, captures and profiles. Internal storage is
19.94 MiB, with two 6 MiB application slots. A missing card leaves internal
storage available. The optional SD vendor lookup pack follows the existing
SD resource workflow.

BOOT opens Command, or acts as the primary timer button. A short PWR press
returns to the clock, or acts as the secondary timer key. Holding PWR for approximately six seconds invokes
the board's hardware power-off circuit. The RTC needs battery-backed power to
retain time through shutdown. USB and saved-Wi-Fi clock setup are available.

This board has no integrated GPS. QMI8658 motion-sensor applications are not
enabled in this profile.

## Watch controls

- The clock opens at startup, unless a personal badge is explicitly configured
  to open at startup.
- Swipe upward from the lower part of the clock, or press BOOT, to open Command.
- In Command, swipe left or right to choose an app and tap the large card to open
  it. RECON, TOOLS, WATCH and SYSTEM jump between groups. The animated icon and
  title identify the selected app.
- Swipe up from the bottom edge of an app to return to Command. Active node,
  recording, upload and USB operations retain their stop/exit controls so a
  gesture cannot interrupt them accidentally.
- Swipe up from the bottom of Command to return to the clock. On the clock,
  swipe horizontally to change faces.
- Settings remains under SYSTEM. Date and time have separate controls.

Clock and timer pages pause background scanning. Recorder and player pages do
the same on this board; returning to the radar resumes its normal scan mode.

## SD music and recordings

Place MP3 or PCM WAV files in `/music` on a FAT32 microSD card and open
**TOOLS → Music**. Select a file to open the player. Pause, resume, stop, position
and volume are available on the player page. Other supported audio files can
also be opened from **SD files**. The player accepts mono or stereo audio at
8–48 kHz and converts it to the board's 16 kHz speaker output.

**TOOLS → Voice Recorder** uses the ES7210 microphones and saves mono 16-bit,
16 kHz WAV files under `/recordings`. Stop the recording before removing the
card. Starting a recording stops playback; stop recording before playing a
file. File names use the device clock when it is set. The 2.06 has a speaker;
the P4 knob's headphone jack and USB Disk mode are not features of this board.

## Install

Choose **Waveshare AMOLED 2.06** in the web flasher. Use **Fresh installation**
for the Waveshare factory demo or firmware from another board profile. This
replaces the ESP32 flash contents, including saved files. Preserve a factory
backup before the first installation if factory restoration is required.

The package contains `factory-0x0.bin`, which flashes at address `0x0`, and
split images with `factory.json` and `update.json`. Update applies only to this
exact Dragon Detector board profile and preserves user files and settings.

Hold BOOT while connecting USB to enter download mode if normal USB detection
fails. Use the native USB port and a data cable.

## Device checks

1. Install the factory package and confirm `badge info` reports this board and
   the selected release version. Confirm the reported flash size is 32 MB and PSRAM is usable.
2. Check all display edges, RGB colors, brightness, every touch corner, drags,
   taps, release behavior and all four orientations. Open menus, keyboard,
   radar, watch faces, timer, badge, BLE Lab and node screens.
3. Check BOOT and PWR actions, timer start/pause/lap, screen wake and hardware
   power-off. Read `amoled status`, `clock hardware` and `clock diagnostics`.
4. Sync the clock, disconnect USB with a charged battery connected, shut down
   and restart. Confirm the retained date and time.
5. Check battery telemetry, charging, speaker alerts at low volume, and a
   FAT32 microSD card. Save and reopen captures and profiles, then confirm
   internal storage works after restarting without a card.
6. Check Wi-Fi and BLE detection against known devices, configured network
   tools on the conference demonstration network, and sustained scanning.
7. Apply an update through the web flasher and confirm saved settings and
   files survive. Run an extended battery-powered demonstration before the
   conference.

## Build and reference

Run `python tools/build_release.py --board waveshare_206`. The package version follows `DRAGON_VERSION`. Pin mapping, the column offset of 22 and initialization follow
the [Waveshare documentation](https://docs.waveshare.com/ESP32-S3-Touch-AMOLED-2.06)
and [manufacturer source](https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06/tree/3de8684cc3b27a8b6aa920157ecf399287528181).
