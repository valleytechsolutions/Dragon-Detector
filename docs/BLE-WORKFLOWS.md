# Bluetooth scanning and advertisement controls

Open **Bluetooth → BLE views** for the Find My monitor, iBeacon contacts,
advertisement inspector and BLE analyzer. Bluetooth contacts can be sorted by
signal or name. Find My and iBeacon lists also offer **Recent** (seen within
60 seconds) and **All RAM** (the retained contact table). Refresh updates a list;
rows keep their observed address and address type when selected.

The Find My monitor displays received family observations and their age. The
iBeacon inspector displays the received UUID, major, minor and measured power.
Privacy mode hides that identity. Saved contacts and changing Bluetooth addresses
do not establish a person's identity or a verified tracker model.

The analyzer plots reports processed by this detector. Each sample divides the
counter change by the actual elapsed time, including delayed UI updates. The
screen shows its last sampling window. Scan pauses and the selected radio mode
affect the graph. It is not a measurement of a transmitter's over-the-air packet
rate.

## Choose the scan policy

**Modes → BLE survey** listens passively. **BLE active survey** requests scan
responses, which can supply advertised names and services. **BLE capture** stays
passive. Opening a monitor or inspector retains the selected radio mode. The
Radar active/passive preference remains separate from these explicit modes.
Boards with passive-only radio interfaces retain their supported mode choices.

## Advertisement sessions

An on-device **START TEST** runs until **STOP NOW**, **BACK**, **HOME**, or leaving
the session. Stop remains outside the scrolling status text. USB commands and
recipe steps retain their explicit timed durations.

The shared advertisement families use individual timing:

| Family | Requested scheduling |
| --- | --- |
| Swift Pair, Google, Samsung, Flipper | 10 ms advertising dwell |
| Apple Juice | 10 ms setup, 500 ms dwell, 10 ms recovery; 20 ms controller interval |
| Sour Apple | 60 ms advertising dwell; 40 ms setup when refreshing its data |
| Mixed | Google, Samsung, Swift Pair, Sour Apple, Apple Juice, then Flipper |

The timing reference is the ordinary advertisement implementation in
[Marauder develop at ab440257](https://github.com/justcallmekoko/ESP32Marauder/blob/ab44025711b2020dbdd634dd66da0f4297dc06d9/esp32_marauder/WiFiScan.cpp#L5982-L6120).
These are host scheduling intervals, not promises of a number of received RF
packets. Rendering, stack work and controller scheduling can add overhead.

Dragon Detector retains its shared, nonconnectable Bluetooth stack. It does not
repeatedly destroy that stack or randomize connectability as the upstream code
does. Controller defaults can therefore differ. Mixed mode uses a deterministic
sequence without carrying a stale initialization flag between formats.

**Starts accepted** counts successful advertising-start operations. It does not
count individual advertising-channel transmissions or reception by another
device. Stop cancels pending scheduler actions before restoring the previous
radio state.

If the controller rejects cleanup, the session is still cancelled and cannot
schedule another start. The screen reports that cleanup is unconfirmed instead
of claiming a confirmed radio stop. Advertising starts use a finite controller
window as well as the application's stop request.

Dragon Detector also provides iBeacon, Eddystone UID/telemetry, BTHome and custom
advertisement transmitters. These are additional Dragon Detector features; the
referenced upstream iBeacon interface is for scanning, details and Fox Hunt.
Their **RATE** setting controls payload refresh, independently of the Wi-Fi rate.
The shared families show **Mode timing** instead of a uniform rate control.

For USB clients, `tool ble-rate N` selects a refresh setting from 1 through 10
for the additional formats. The older `tool rate N` command still sets the
Wi-Fi rate and retains its legacy override for USB-started BLE sessions. It
does not change the on-device BLE setting. `tool ble-rate N` clears that legacy
BLE override. Recipe rates apply to their own steps. None of these controls
override the fixed timing of the shared advertisement families.

`MODE_STATUS` exposes `wifi_rate`, `ble_rate`, `usb_ble_rate`, `ble_timing` and
`stop_unconfirmed` alongside the existing status fields.

## Compatibility limits

This is a compatibility update for supported scanning, display and ordinary
advertisement workflows, not a byte-for-byte copy of Marauder firmware. Dragon
Detector keeps valid advertisement-length framing, including for the Flipper
format, and its existing board capability restrictions.

Capture Studio exports raw advertisement CSV. Recon sessions use the RCN1
observation format. Neither format represents connected Bluetooth link-layer
traffic. The upstream saved Find My JSON target-list workflow is not implemented
by these changes; retained contacts and notebook exports are different objects.

Host tests can check scheduler cancellation, data formats, scan policy and
screen controls. Receiver behavior, actual radio rate and touch acceptance on a
particular board require physical testing.
