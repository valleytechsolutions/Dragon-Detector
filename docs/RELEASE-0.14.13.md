# Dragon Detector 0.14.13

The Waveshare ESP32-S3-Touch-AMOLED-2.06 now combines the native rectangular UI
with the complete shared Dragon Detector application.

- Radar artwork, themed sweeps and custom clock hands adapt to both 410 × 502
  portrait and 502 × 410 landscape layouts.
- Clocks fill the screen without footer buttons. Swipe upward from the lower
  half to return to the previous page; swipe horizontally to change the face.
- Radar controls, menu tabs, timer controls, clock settings and node screens
  use the available rectangular space. SD capture labels match the board's storage.
- The existing Wi-Fi and Bluetooth tools, BLE Lab, GATT tools, recipes,
  Biscuit/JCMK nodes and USB HID/BadUSB remain included. No radio engine or
  feature selection is removed for the 2.06.

Use **Update** only on an existing Dragon Detector AMOLED 2.06 installation
to preserve settings, badges and saved files. Use **Fresh installation** for
the Waveshare factory demo or a different board profile. The optional
[SD resource pack](SD-RESOURCES.md) remains compatible.

The P4 Knob remains on its separate beta release. This update does not add
microphone recording or IMU applications to the 2.06. Theme Creator support
for rectangular displays remains deferred; Badge Studio supports the native
410 × 502 badge canvas.

Validation: the 2.06 build, 194 web tests, native portrait/landscape clock
navigation, tiled/full rendering, board pin and rotation checks, and the
shared core, storage-gating, RTC, node-radio and HID regression checks passed.
The physical 2.06 booted with 23 startup self-tests passing. Its clock, SD
resource pack and saved settings survived an application update; Attacks,
BLE Lab, Modes, BadUSB and clock pages opened on the display. The radio
engines and feature build flags match the existing official source. Active
wireless operations have not been rerun for this UI update.
