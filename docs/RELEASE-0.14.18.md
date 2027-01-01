# Dragon Detector 0.14.18

A reliability release. It fixes several crashes and freezes, and corrects
radio, wardrive upload, recipe, display and installer behaviour found in a full
review of 0.14.17. It adds no new features.

## Freezes fixed

- Wardriving no longer freezes when Bluetooth failed to start. It refuses to
  start and says Bluetooth is unavailable until a restart.
- Leaving BLE Lab no longer hangs the radar when Bluetooth fails to restart.
  The radar continues with Wi-Fi only and the screen says so.
- Loading a damaged saved BLE Lab profile no longer replaces the workspace
  with unchecked data. Stop and Home now end a long GATT read.

## Radio, wardriving and recipes

Hidden networks no longer raise evil-twin alerts. BLE active survey stays
active after a node mode ends. Wardrive uploads keep files that failed to send
retryable, do not start while a recipe or mission is running, keep Cancel and
are no longer cut off by the network-tool time limit. Automatic clock recovery
over Wi-Fi waits for recipes, missions and radar capture.

Recipes now stop only the sessions they started, including when a user replaces
a session before the next loop or within the same clock tick. They also say when
the previous mode could not be restored. Opening the network list or choosing
the current mode
during a RAM capture no longer stops it or unlocks its channel, and mission
observations made while a capture saves are kept.

## Display, controls and audio

Quick taps register on the touch boards that could miss them, notices raised
away from the radar are shown, and static clock faces stop repainting. The
CrowPanel redraws after a display timeout, and the Watcher turns SD event
logging back on after a refused sleep. The Lite, Dial and Chain Captain
stopwatches record the moment of the button press, and the Chain Captain no
longer misses a quick key press. The audio player no longer stays on Playing
after a cut-off tone or a speaker failure.

## Web flasher

Large capture downloads time out only when the board stops responding, and an
unexpected file name no longer hides the capture list. Clock sync works on a
board whose storage is missing or unformatted, the chosen personal theme is
still installed when the clock step fails, and Theme Studio notices an
unplugged board.

The Waveshare P4 Knob now installs from this site. When an installation
starts, every P4 file is downloaded once and checked against its SHA-256, and
the installer writes exactly those checked files. It confirms an ESP32-P4
revision 3.x chip with 32 MB flash before it erases or writes anything. Update
still checks the running board and its app slot first. After a failed
installation, the installer's Back button works again instead of leaving a
window that cannot be closed.

## Waveshare P4 Knob 0.14.18 Beta 2

The P4 Knob beta fixes recipe ownership and native session recovery. A later
`node stop` cancels a
pending node resume, the radar resumes after a node started in standby or
during a recipe restore, a refused sleep or power-off turns SD event logging
back on, and a tone cut off by file playback leaves the player idle. Choosing a
detector profile while a recipe runs now ends the recipe and keeps that
profile. Its bootloader, partition table and file system image are the ones
the 0.14.17 Beta 2 package already installs.

## ESP-Mosaico 1.2 0.14.18 Beta 1

The Mosaico beta is rebuilt from its native board sources. It fixes remembered
node startup, queued touch input and recipe ownership, while retaining the
existing passive radio capability limits and dedicated fresh-install flow.
Matching [source and relinking materials](https://valleytech-dragon-detector.pages.dev/resources/mosaico-build-materials-0.14.18-beta1/README.html)
accompany the package. The updated application has not been tested on a physical
Mosaico.

## Installation and validation

Use the [web flasher](https://valleytech-dragon-detector.pages.dev/) and select
the exact board. Compatible updates preserve settings and filesystem data.
Fresh installation follows the selected board's erase and storage rules.
Existing beta, experimental and development profiles keep their status.

The fixes that can run without a board are covered by host tests. All 69 shared
host commands passed, including 268 JavaScript tests and the sanitizer checks.
The Waveshare 2.06, M5Stack Chain Captain, Waveshare C5 1.69, Waveshare P4 Knob
and ESP-Mosaico packages were rebuilt from their own board sources with the
applicable fixes and separate native checks. All 20 current ESP hardware
packages use version 0.14.18.

None of these changes has been checked on physical hardware yet. Bluetooth
start failures, touch timing, display drivers, sleep handling, audio playback,
CSI capture and the board-specific stopwatch, key and dial changes still need
confirmation on each board. The P4 Knob's new installer path has been checked
with host tests and in a browser against a simulated ESP32-P4, not yet with a
real knob.
