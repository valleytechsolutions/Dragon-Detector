# Dragon Detector 0.14.17

Fixes early termination of interactive radio sessions and keeps their Stop
control visible. Bluetooth gains individual advertisement scheduling and
additional scan and inspection views.

## Session controls

On-device Wi-Fi and BLE tests continue until Stop, Back, Home, or leaving the
session. The Stop control remains outside scrolling status text. Explicit USB
and recipe durations remain supported. Selecting a different scanned Wi-Fi
network returns to the same test review with address-based target selection.

Stopping a BLE session cancels pending scheduler actions before restoring the
previous radio mode. If controller cleanup cannot be confirmed, the interface
reports that condition instead of claiming a confirmed radio stop.

## Bluetooth workflows

The shared advertisement families use individual scheduling based on
[Marauder develop at ab440257](https://github.com/justcallmekoko/ESP32Marauder/tree/ab44025711b2020dbdd634dd66da0f4297dc06d9).
They display **Mode timing** instead of sharing a ten-per-second refresh ceiling.
Additional Dragon Detector formats, including iBeacon transmission, retain a
separate payload-refresh setting. **Starts accepted** counts successful host
operations; it does not measure packets transmitted or received over the air.

New views include active BLE survey, signal/name sorting, recent/all retained
contacts, Find My monitoring, decoded iBeacon details, a raw advertisement
inspector and a processed-report analyzer. Passive survey and capture remain
available. Hardware with passive-only radio interfaces retains those limits.

This is not a full or byte-for-byte Marauder port. Dragon Detector retains its
shared Bluetooth stack and additional formats. The upstream saved Find My JSON
target-list workflow is not included. See [Bluetooth workflows](BLE-WORKFLOWS.md)
for timing, capture formats and compatibility details.

## Installation and validation

Use the [official web flasher](https://valleytechsolutions.github.io/Dragon-Detector-Flasher/)
and select the exact board. Compatible updates preserve settings and filesystem
data. Fresh installation follows the selected board's erase and storage rules.
Existing beta, experimental and development profiles retain their status.

The preceding 1.85B candidate passed all 60 host workflow commands, including
211 JavaScript tests, and the final navigation checks passed across ten display
configurations. On a Waveshare LCD 1.85B, the owner confirmed Wi-Fi Stop and Back,
Home cancellation, and working Bluetooth modes tested during acceptance.
The complete per-mode Bluetooth matrix and other boards' physical acceptance
remain unverified. These observations do not establish over-the-air throughput
or reception by another device.

Release packages include exact source commits, application checksums and flash
layout metadata. Preserved native board packages use their own source and
packagers. Mosaico remains a physically unverified, fresh-install-only beta;
P4 retains its separate beta installer and passive radio capability gates.
