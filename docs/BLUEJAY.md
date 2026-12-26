# BlueJay · manual ALPR / Flock GPS sightings

BlueJay is a Tools workflow on GPS-capable Dragon Detector boards. You visually
confirm a camera, then tap **LOG SIGHTING** to append a GPS-stamped row. It does
not auto-log radar detections and does not replace GPS wardrive.

Source workflow: [JazzActual / bluejay](https://github.com/JazzActual/bluejay).

## Boards

Available when the same GPS gate as wardrive is ready:

- Waveshare AMOLED **1.75-G** (onboard LC76G)
- Waveshare AMOLED **1.75** / LCD **1.85B** with external NMEA GPS enabled
- Experimental Waveshare AMOLED **2.16** with external NMEA GPS enabled on
  UART RX GPIO44; receiver acquisition and sighting logging still need physical
  validation on this profile
- Seeed Watcher with its GPS UART

A FAT32 microSD card is required. Sightings are stored at
`/dragon/bluejay/sightings.csv`.

## Use on the device

1. Open **Tools → Radio toolkit → BlueJay** (shown when GPS is available).
2. Wait for **GPS FIX**.
3. Tap **LOG SIGHTING**. Without a fresh fix (within about 3 seconds) the button
   stays disabled / refuses with **NO FIX**.
4. **CLEAR** erases the CSV after confirmation. **MENU** closes BlueJay.

BlueJay cannot open while a GPS wardrive, wardrive upload, or node mode is
active. Close BlueJay before starting those tools.

## Offload

| Method | How |
|---|---|
| Card pull | Copy `/dragon/bluejay/sightings.csv` from the microSD |
| SD browser | **Utilities → SD files** |
| USB serial | `bluejay dump` (CSV) or `bluejay geojson` |

CSV columns match standalone BlueJay: `id,utc,lat,lon,alt_m,hdop,sats`. Drop the
file into the [BlueJay map viewer](https://jazzactual.github.io/bluejay/).

## USB commands

| Command | Result |
|---|---|
| `bluejay status` | GPS / count / last / path |
| `bluejay open` | Open the session (same busy rules as the UI) |
| `bluejay close` | Close the session |
| `bluejay log` | Append one sighting from the current fix |
| `bluejay dump` | Stream CSV |
| `bluejay geojson` | Stream GeoJSON FeatureCollection |
| `bluejay clear DELETE` | Erase the log (exact wording required) |

SoftAP export from standalone BlueJay is not included here.
