# Dragon Detector 0.14.16

Adds BlueJay GPS sighting logs and an installable experimental Waveshare AMOLED 2.16 profile. It also restores old Radio Tools links to the saved-capture downloader.

## BlueJay GPS sighting logs

BlueJay records manually marked sightings on supported GPS/SD hardware and exports CSV or GeoJSON. Logging requires available storage and a recent valid GPS fix. Other tools cannot take over resources while a BlueJay session owns them.

This release checks short writes, failed clears, malformed log rows, failed reads and interrupted exports. An incomplete export is reported as a failure, and a failed clear preserves the existing log. See the [BlueJay guide](BLUEJAY.md) for controls and requirements.

## Waveshare AMOLED 2.16

The **ESP32-S3-Touch-AMOLED-2.16** has a dedicated experimental installer profile for its 480 × 480 square display. Choose the exact 2.16 profile; it is separate from the 1.75, 1.75-G and 1.75C hardware.

Optional external UART GPS uses GPIO44 and a separate saved configuration. GPS is off by default. The square display geometry is also represented in the web tools. See the [hardware guide](WAVESHARE-AMOLED-175.md).

The contributed display profile was reported working on an earlier firmware build. The complete 0.14.16 image still requires physical acceptance on this board, so it remains experimental.

## Capture downloads

Old `#radio-tools` bookmarks open [Radio captures](https://valleytech-dragon-detector.pages.dev/captures.html). Links with P4 or Mosaico board selections keep that selection and reach the downloader. Saved PCAP and CSV downloads check their expected size and CRC.

## Installation and validation

Use the [official web flasher](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/) and select the exact board model. Compatible update manifests preserve saved settings and filesystem data; fresh installation resets storage as described by the selected installer.

Release validation covers firmware compilation, host regression tests, board identity and web-tool compatibility, package checksums, flash layouts and installation manifests. Browser transfer checks use simulated devices. Physical GPS acquisition, SD logging and USB installation are separate hardware acceptance checks; beta and development profiles retain their stated status.
