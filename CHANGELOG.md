# Changes

## 0.14.18

- Stop wardriving, the radar and BLE Lab from freezing when Bluetooth fails to start or restart. Wardriving refuses to start and says why, and the radar keeps scanning Wi-Fi and says Bluetooth is unavailable.
- Check a saved BLE Lab profile before it replaces the workspace, let Stop and Home end a long GATT read, and remove bonds by address with `lab forget`.
- Keep BLE active survey working after a node mode ends, and keep a node searching for its core when its link key is lost during a report.
- Stop hidden networks from raising evil-twin alerts, and correct the Flipper signatures listed in the detection guide.
- Wardrive uploads: a failed connection no longer marks every CSV as uncertain, an upload does not start while a recipe or mission is running, Cancel is kept, upload batches are not cut off by the network-tool time limit, and home network names and passwords keep their spaces. OWE and WAPI networks are logged with their encryption, and WPA3-192 networks as RSN instead of unknown.
- Automatic Wi-Fi clock recovery waits for running recipes, missions and radar capture.
- Recipes stop only the sessions they started and say when the previous mode could not be restored. Opening Survey / select network or selecting the current mode again no longer stops or unlocks a RAM capture, mission observations made while a capture saves are kept, a retried mission write no longer duplicates records, and the portal's 30-second start keeps the timed-test duration.
- A refused sleep or power-off on the Watcher turns SD event logging back on.
- Show notices raised away from the radar, register quick taps on the AMOLED 1.75C, 1.75, 2.16 and 2.06, LilyGo 1.75 and CrowPanel, keep brightness at 100% or below, and run page-leave steps when USB changes the clock face.
- Radar and watch faces: re-entering the radar no longer shows old dots, static faces stop repainting, dial artwork is reused between tiles instead of decoded for every tile, page dots stay inside round screens, and the 2.06 retries clock artwork after a memory shortage.
- Display drivers: the CrowPanel redraws a frame after a timeout and the Watcher cancels a touch cleanly.
- Audio: a tone cut off by voice playback and a voice clip on a failed speaker no longer leave the player showing Playing.
- CSI capture recalibrates instead of dropping beacons when its first frame had a different layout.
- Lite, Dial and Chain Captain: the stopwatch records the time of the button press, the Chain Captain no longer misses a quick key press, the Dial brightness preview closes when USB switches menus, and a two-finger touch is no longer counted as a touch-bus failure.
- An interrupted USB `put` no longer blocks later uploads to the same path.
- Web flasher: large capture downloads time out only when the link stops responding, an unexpected file name no longer hides the capture list, clock sync works on a board whose storage is missing or unformatted, the chosen personal theme is still installed when the clock step fails, Theme Studio notices an unplugged board, the badge preview crosshair is centred, and the update text names the right layouts.
- Release tooling: stricter checks of packages, cache tokens and carried-over files, and release deployment logs close cleanly on Windows. The deployed install counter Worker limits daily completions while preserving its existing total.
- These fixes passed host tests and builds; they have not yet been confirmed on hardware.
- Waveshare P4 Knob 0.14.18 Beta 2: a later `node stop` cancels a pending node resume, the radar resumes after a node started in standby or during a recipe restore, a refused sleep or power-off turns SD event logging back on, a tone cut off by file playback leaves the player idle, and a detector profile chosen during a recipe ends the recipe and is kept.
- The P4 Knob installs from the web flasher again. When an installation starts, every P4 file is checked against its SHA-256 and the installer writes exactly those checked files; it confirms an ESP32-P4 revision 3.x chip with 32 MB flash before it erases or writes anything.
- After a failed installation, the installer's Back button reopens the USB port once the loader releases it, instead of leaving a window that cannot be closed.
- ESP-Mosaico 1.2 Beta 1 is rebuilt as 0.14.18 with remembered-node startup, queued touch input and recipe ownership fixes. Its existing capability limits and fresh-install flow remain in place; updated hardware validation is pending.

## 0.14.17

- Keep interactive Wi-Fi and BLE test sessions running until Stop, Back, Home, or leaving the session. Recipe and USB commands retain their explicit durations.
- Keep the live-session Stop button visible outside the scrolling status area.
- Return to the test review after changing its selected Wi-Fi network, while retaining MAC-based selection and live survey checks.
- Review session and target-selection controls against ESP32 Marauder develop `ab440257` (v1.22.0).
- Replace the shared BLE advertisement refresh ceiling with individual mode scheduling, and keep additional-format BLE refresh settings separate from Wi-Fi rates.
- Add active BLE survey, address-stable contact sorting, recent filters, Find My monitoring, decoded iBeacon details, an advertisement inspector and a processed-report analyzer.
- Check session cancellation and complete navigation button bounds across supported display layouts.

## 0.14.16

- Add BlueJay GPS sighting logs on supported GPS/SD profiles, with checked CSV and GeoJSON export, fresh-fix checks, and session ownership handling.
- Preserve existing BlueJay logs when writes or clearing fail, and report incomplete exports instead of marking them successful.
- Add an installable experimental Waveshare ESP32-S3-Touch-AMOLED-2.16 profile, with its own board identity, square display layout, and GPIO44 external GPS configuration.
- Restore old Radio Tools bookmarks to the capture downloader, including links that retain a P4 or Mosaico board selection.

## 0.14.15

- Fix automatic Wi-Fi clock recovery timing and AMOLED 1.75C network initialization headroom.
- Fix Radar Settings compatibility with the LockPickingDev theme and retain existing device-response formats.
- Restore verified USB downloads for saved radio captures from both web flashers.

## 0.14.14

- Add the LockPickingDev locksport theme with animated logo artwork, a custom lockpick radar sweep, analog lockpick clock hands and a matching timer across theme-capable hardware.

## 0.14.13

- Integrate the AMOLED 2.06 rectangular UI with the complete shared firmware, including Wi-Fi and Bluetooth tools, BLE Lab, recipes, wardriving nodes and USB HID.
- Fill portrait and landscape clocks without footer buttons; swipe upward from the lower half to return, or horizontally to change the face. Preserve themed radar sweeps and clock hands.
- Improve 2.06 radar touch areas, capture storage labels, menu spacing, clock settings, timers and node screens. Other boards keep their existing controls and feature selection.

## 0.14.12 · Waveshare P4 Knob Beta 2

- Add the P4 knob as a separate beta with the animated launcher, MP3/WAV playback, voice recording, USB Disk, passive radar and Biscuit/JCMK node modes. Portal and Room Motion are pending.

## 0.14.12

- Waveshare LCD 1.85B: make HOME wider and enlarge its touch area on regular pages and the locksport timer. The owner confirmed HOME is easy to tap and the layout stays clean on a flashed preview. Other boards keep their existing layout.
- Stable boards on the already-updated companion flasher follow the official release catalog; its board description no longer pins the 2.06 port to a particular patch version.

## 0.14.11

- Waveshare LCD 1.85B: raise and enlarge the radar's TARGETS and TOOLS buttons while keeping the summary and tracking labels clear. The owner confirmed both controls respond reliably and the layout looks clean on the flashed device.
- The companion flasher checks the official release catalog when a stable board is selected, then loads that board's verified release manifest and binaries. Separate beta packages remain local to the companion site.
- All other 0.14.10 firmware features and board profiles continue in this release.

## 0.14.10

- Wi-Fi attacks now put the live scanned-network selector at the top of the menu. Tapping an AP returns to the Wi-Fi test choices, and the chosen network stays visible and selected across those menus. No test starts on selection; fresh AP/client checks still apply when a test starts.
- Reviewed ESP32 Marauder `develop` through `95efbb2` (v1.21.0). Open Wi-Fi beacons now include the extended rate element, random beacons reuse 30 consistent SSID/BSSID identities for 10 seconds, and a full Wi-Fi transmit queue gets bounded retries without ending the session.
- SD-capable boards add `get framed /path` with base64 chunks, offsets, length and CRC32. The existing raw `get /path` command remains available. Dragon Detector already had selected AP/client workflows, targeted EAPOL capture and portal cleanup; the Marauder C5 display startup change targets different hardware.
- Waveshare 1.85B handles taps arriving during a page update before painting the next frame. The owner confirmed responsive touch and scanned-network selection on the updated device. The radio behavior and framed serial transfer still need separate physical checks.

## 0.14.9

- Combines the 0.14.8 node release with Dag's BadUSB and DagNazty work, which also used the number 0.14.8 on GitHub. [Release notes](docs/RELEASE-0.14.9.md).
- **BadUSB keyboard scripts** (by Dag) on native-USB S3 profiles: a one-shot USB keyboard mode entered from Utilities → BadUSB (Dial: Menu → Tools → BadUSB). Normal boots keep USB serial and flashing. Scripts run only on a second, deliberate RUN press in keyboard mode; EXIT, reset or power cycle returns to USB serial. DuckyScript subset, US layout, upload and selection over USB (`tools/badusb_upload.py`). Not on Waveshare Lite or Watcher (USB-to-serial bridges). [BadUSB](docs/BADUSB.md).
- BadUSB and the node modes never share the device: BadUSB refuses while BISCUIT NODE or JCMK Node runs (`Stop the node first`), the node modes refuse in keyboard mode and while a script types, and the restart into keyboard mode does not resume a remembered node (it resumes after leaving keyboard mode).
- **DagNazty Dark** (theme 46, watch 49), **DagNazty Digital** (47, watch 50) and **DagNazty Dark Digital** (48, watch 51), and a redesigned DagNazty analog dial, by Dag.
- **LockpickingVlad** (theme 49, watch 52): eagle and padlock portrait, gold McTickler sweep, lockpick hands and the locksport timer. Its local test build used 46 and 49; those IDs stay with the published DagNazty themes.
- The Dial's Tools menu lists Modes and then BadUSB; a refused node start under Modes scrolls its full reason again.
- Waveshare 1.85B: touch reset and retry, and taps made during a radar redraw are kept for the page they were made on. SenseCAP Watcher: separate touch and wheel polling, touch-bus recovery with backoff, one pending wheel move with no backlog, touch priority over queued wheel input, `watcher touch recover` and input counters. Both were prepared for 0.14.3 and are first released here.
- The streamlined web flasher and Badge Studio artwork repair; old detector-tool bookmarks open the installer. The DagNazty compatibility check starts at 0.14.9.

## 0.14.8

- **BISCUIT NODE and JCMK Node** on every board profile (full boards under Tools → Modes, the first two entries; M5Stack Dial under Menu → Tools → Modes; Waveshare Lite on its MODES page; USB `node biscuit` / `node jcmk`). The Dragon Detector becomes a scan-only wardriving node: it finds the core by itself on channel 6 and sends each Wi-Fi network (and, for a JCMK core, each Bluetooth LE device) over ESP-NOW. The core adds time and GPS and keeps the log. While a node runs, everything else is paused. The node screen is black and white with the core's logo, the Wi-Fi network count, BLE/SENT/channel counts and EXIT. See [BISCUIT NODE and JCMK Node](docs/NODE-MODES.md).
- BISCUIT NODE joins a Biscuit in Extended mode and stays a node for the whole Biscuit wardrive. Once linked it shows **WAITING FOR WARDRIVE** and only checks in; it scans when a wardrive started in the Biscuit app gives it the Wi-Fi role, and goes back to waiting the moment the wardrive is stopped: on the Biscuit's stop message (type 8, seen in the field when a wardrive was stopped in the app), on role 0, or, if the stop message is missed while the node scans away from channel 6, when two rounds of introductions in a row that the Biscuit answers bring no role, about two minutes after the stop at most. A new wardrive gets every network in view again. A Biscuit in Secure mode is reported on screen (**SET BISCUIT TO EXTENDED MODE**). Linked to a real Biscuit on a 1.75C on November 17, 2026.
- Leaving a node is deliberate: EXIT then CONFIRM on screen, or, where the board reports a hold, hold its button and hold it again (or tap CONFIRM) within 5 seconds: BOOT for about 2 seconds on the 1.75C, BOOT for about 0.7 seconds on the 1.85B and 1.43C, the knob for about 0.8 seconds on the CrowPanel 2.1 and Watcher, the front button on the Dial, BOOT on Lite. Quick presses, double presses and knob clicks never leave; they show how to leave for 3 seconds. Confirming needs half a second without a press, so a burst of quick taps does not leave either.
- USB while a node runs: `node status` (link, role, waiting, counts, timing), `NODE_EVENT` lines for what the core sends (linked, core lost, role, channels, the end of a Biscuit wardrive, mode changes, unknown messages once each) and `NODE_EXIT_PRESS` / `NODE_EXIT_IGNORED` lines for button presses. `node trace on` adds a line for every node message heard and sent, for field logs. Commands that would use the radio answer `NODE_BUSY`, and the web flasher's USB tools say so in plain words.
- **A sleeker radar on full boards** (every profile except Lite and Dial). Valleytech gets a gold bezel and labels with an electric-cyan phosphor sweep, a cyan ring that lights where the sweep passes, cyan status text and a breathing centre jewel; its theme description now reads *Gold bezel / cyan sweep / VTS logo*. The palette themes (Green radar, Dragon Ball, Black / gold / red, Marauder and the other themes without their own sweep) get the same phosphor sweep in their sweep colour and a breathing centre marker. On every full-board theme a live dot glows and sends out one ring that grows and fades over 1.1 s when a reading arrives, replacing the 0.6 s halo; a Hunt target is framed by four turning arcs; callouts, the status line and the radar buttons sit on dark plates with a thin outline. On Lite and Dial the Valleytech sweep keeps its light wedge drawing but turns cyan to match; nothing else changes there. Themes with their own sweep or artwork, logos and the README, flasher and theme-page previews are unchanged. The animation is decorative and does not measure bearing or radio activity.
- **Less radar drawing per frame on full boards.** The static radar face is drawn once per theme into PSRAM and reused (the 1.75C redrew the whole 466 px field every frame on every theme), and each frame repaints only the strips the sweep crossed, the dots and labels whose look changed, and the centre; anything else, or more than 60% of the panel, repaints in full. Running the firmware's own renderer on a desktop build of the bundled LVGL at 466 px, a frame repaints 36–38% of the panel and costs about half the processor instructions of the old full redraw (8.3 M against 18.1 M on Valleytech), with no pixel left stale against an independent full render over 150 frames on six themes, including frames where a popup closes or the screen is captured between radar frames. Animated fields (Can Commander, Capsule Corp, HaleHound, Nyan Devices) and custom sweeps still repaint in full. The radar frame interval follows the measured paint time, between 66 and 100 ms, so the radios keep their share of the processor. Uses about 1.3 MB of PSRAM on 466 px boards (cached field 434 KB, sweep angle and radius map 869 KB, tables and repaint marks about 23 KB) and 280 bytes more internal RAM on the 1.75C; without PSRAM the radar draws live as before. Adds read-only USB `radar paint` (frames, full repaints, paint time, repainted pixels, frame interval, cache state) and `radar paint reset`. On a 1.75C (November 17, 2026) every frame over two minutes was a partial repaint, taking 73 ms on average and 102 ms at most, at about 10 frames a second; the UI pass took 71 ms against 168 ms in 0.14.7, and none of 8,730 observations was dropped.
- Fewer lost frames: the observation pool grows from 96 to 240 entries on PSRAM boards (M5Dial keeps 16), a backlog above a quarter of the pool earns a 20 ms processing pass instead of 4 ms, and queued observations are also handled right after each UI pass. A 1.75C had dropped about 30% of roughly 62 observations per second because a 168 ms radar frame outlasted the queue. With this change, before the new radar look, a 1.75C dropped none of 13,638 observations in 5½ minutes (November 16, 2026).
- The RSSI filter is gap-aware. After more than 1.5 seconds without a sample the median uses only new samples; the first takes at most 55% of the weight and moves the value by at most 8 dB, and two new samples more than 6 dB apart count as one spike. Simulated 63% response to a 20 dB change at the default setting: access point 6.6 s to 2.3 s, 100 ms BLE advertiser 3.1 s to 2.1 s, 2 s advertiser 9.9 s to 5.9 s. A single faded or spiked reading after a gap can move a sparse dot by up to 8 dB, which the old filter ignored. The four-second trend still uses the 0.14.7 filter, so a stationary device is not reported as rising or falling more often than before. Even sample counts use a true median.
- Wi-Fi contacts and the Hunt channel lock use the channel an access point advertises (DS Parameter Set, 1–11) instead of the channel the frame happened to be received on. Off-channel readings are counted, not rejected: `scan status` appends `adv_frames` and `adv_mismatch`.
- A full contact table now evicts unclassified addresses the radar is not showing before classified contacts. Long-silent contacts still go first, watched contacts last, and a live higher-priority detection stays protected.
- Adds read-only USB `radar signal` on every profile: per-contact raw/filtered RSSI, spread, accepted samples, mean and longest wait between samples, age and receive/advertised channel, with addresses shortened to two bytes. `RADIO_STATS` appends `pool`, `handled`, `late` and `long_batches`.
- Weak radar dots no longer stack on two rows. Outside radius 62 the address angle is spread evenly over the arc that clears the logo and controls; the RSSI radius is unchanged. At the outer ring 0.14.7 put 256 of 360 angles on two rows. Plot points are built once per frame instead of once per display tile.
- Radar freshness is explicit: live (heard within 10 s, full brightness), fading (10–30 s, about half brightness, no highlight or halo) and the unchanged segmented recent marker. The 205/255 brightness floor that made a 29-second-old dot look current is gone. The halo flashes on reception for 0.6 s instead of pulsing on a timer.
- The full-board radar status row shows `live` and `recent` counts instead of one target total. Recent includes fading dots; when the row would not fit on one line it is shortened to `+N`. Lite and Dial are unchanged.
- Wi-Fi Hunt revisits the target channel between sweep hops. Its share of the 6.6 s cycle is unchanged at 2.4 s (36%); the longest wait for it falls from 4.2 s to 2.4 s with exact timing, and the sweep order stays fixed during a Wi-Fi Hunt so no channel waits more than 6.4 s (8.4 s before). When the main loop is slow, visits are budgeted at the pace hops actually keep, so a steadily slow loop does not lengthen the cycle. Simulated on the host, not measured on hardware.
- Adds a quiet **BLE radios near** line to the radar on every board, including Lite and Dial: `5 BLE RADIOS NEAR / 2 STEADY`. It counts BLE radio addresses heard at -70 dBm or stronger (three hits over at least 2.5 s of BLE listening to enter, 20 s of listening below -82 dBm to leave) and how many have stayed about five minutes. It counts radios, not people, and is not a distance; a hidden line does not mean nobody is near. A phone's address change is joined only in a quiet place (at most six radios near or being confirmed), for an address that was already steady, when exactly one old and one new address fit and the old one then stays silent; in a busy place nothing is joined, so the count is briefly one high and that radio loses STEADY for about five minutes. After a radio pause of 15 s or more the number stays hidden until it has warmed up again and then counts only radios heard since. It never notifies, sounds, vibrates, logs or stores an address, shows no arrivals or departures, ignores Wi-Fi, and is hidden at zero, while warming up, when BLE has not been heard for 15 s, and under a deauth or BLE-spam warning. On by default; **Settings → Theme & radar** (full boards) or USB `radar near on|off` and `radar near level <-85..-55>` change it, and read-only `radar near` prints the aggregate counters. Uses about 660 bytes of static memory and no heap. The level, margins and address-change pairing come from a host simulation; none is measured on hardware.
- The CSI signal monitor becomes **Room motion** (Radio tools, full boards): *Senses movement near this detector while it sits still. Not people, position or count.* Its model is ported from ESP32 Marauder's MIT `CsiMotionModel` (amplitude spread, shape decorrelation and detrended phase, median/MAD calibration) with additions: DC and guard tones are dropped (51 of 64 LLTF tones), an isolated corrupt packet is skipped (Hampel test), calibration needs 15 usable windows, MOTION needs two windows over the limit to enter and two under it to leave (three when windows hold fewer than ten samples), HOLD lasts 15 seconds after the last motion, and motion that returns within HOLD continues the same logged interval. The limit is 2.5 times Marauder's, because its own limit entered MOTION 10 to 30 times an hour on synthetic still data; with the change host simulation gave 0 and 1 entries per 1000 still minutes at two noise levels and 4 per 500 at a higher one. States are STILL, MOTION, HOLD, LOW DATA and CALIBRATING, with a placement margin on screen. When the selected AP sends only DSSS frames (usual for beacons), the screen says *This network's beacons carry no motion data; choose another network* instead of sitting in LOW DATA. Three windows in a row with a large RSSI jump, or a spread jump across nearly all tones, or MOTION/HOLD lasting 30 windows with RSSI 4 dB or more off the calibrated level (an AP power step or raised noise floor otherwise held MOTION in an empty room), show *Signal changed (detector moved or something close); recalibrating* and recalibrate instead of reporting motion; this is a heuristic, not a motion sensor. Recalibrating ends an open motion interval. The radar (hopping, detections and alerts) pauses while it runs. No popup, sound or alert: MOTION shows only on the monitor screen and USB. `csi status` adds a `RECON_CSI_ROOM` line, `csi history` adds `state` and `margin` columns and the last 12 motion intervals. It stays passive; joining or sending to the AP would be the next step where passive traffic starves, and is not implemented. It needs a still detector and a still AP with OFDM traffic, can be set off by movement in adjacent rooms, fans, pets or doors, and makes no through-wall claim. Tuned on synthetic data only; not validated on hardware.
- Room motion picks its network on its own screen. It lists nearby networks by signal (name or hidden, channel, dBm) from the radar's passive listening, turning listening on for the list if the radar was off; one tap starts calibration and stays on the screen, **AUTO** picks the best fresh network and **LAST** offers the remembered last network (BSSID and channel in NVS) when it is heard again. Networks that gave motion data earlier in the session are listed first, ones that gave none last. While running, **CHANGE NETWORK** returns to the list and, when the diagnosis finds no motion data, **TRY NEXT** starts the next network in one tap. The old route through *Survey / select network*, which also switched the radio mode to Wi-Fi survey and opened the attack client picker, is no longer needed. Choosing a network does not touch the attack target, a Hunt, a Watch rule or the radar channel lock. USB adds `csi networks`, `csi start auto`, `csi start N` and `csi start next`; `csi start` keeps its old meaning.
- **One notification per device per visit.** A device now gets one card, sound, Alerts row and USB `ALERT` line, and nothing more while it stays around; it notifies again only after 15 minutes with nothing heard from it (Settings → *Alert again*: 15 min away, 60 min away or after restart, replacing *Auto quiet*). Before, a nearby camera access point alerted about ten times an hour, a watched device showed LOCKED ON, a tone and a new Alerts row every 10 seconds and its card came straight back after DISMISS, and a device pushed out of a full contact table started over. Watched devices follow the same rule (LOCKED ON once per visit, still shown in quiet mode). A better signature for the same device in the same visit does not notify again. Deauth bursts (per channel, 10 minutes), BLE advert bursts (per group, 10 minutes) and open/protected SSID conflicts (per access-point pair, 30 minutes) notify once per incident and stay quiet while it continues; they no longer skip the limit. Repeats are silent and add `xN, last Ns ago` to the existing Alerts row, and identical messages within a minute fold into one row (a failing BLE scan no longer fills the list). The visit table lives outside the contact table (512 addresses in PSRAM, 64 on Lite and Dial) and is cleared by a restart. Saved *Auto quiet* values do not carry over; everyone starts at 15 minutes. The radar, history, contact details and Hunt audio are unchanged, and alert decisions are no longer made on every packet. New read-only USB `alerts status` and `visits status`, also on Lite and Dial. Host tests cover the rule; it has not been tried on hardware yet.
- **No repeat notifications after pausing, and fewer incident repeats.** Time the radar is not listening (paused, clock or timer, Room motion, BLE Lab, other radio tools, BLE-only or Wi-Fi-only modes) no longer counts as a device being away, so resuming does not notify again for devices that never left; before, any pause of 15 minutes or more did. Visits also survive button sleep and software resets (RTC copy of the 128 most recent). Disconnect bursts are now one incident per access point and channel, SSID conflicts one per SSID and open access point (a mesh network is one), and every incident stays quiet for at least the *Alert again* time (until restart when set so); a device already in an incident that notified does not notify for another of that kind in the same visit, so a home access point's occasional roaming bursts no longer notify all day. Incidents never show as LOCKED ON / WATCH LIST HIT, even for a watched device, and follow quiet mode. Each notification now always gets its own Alerts row, SD line and USB `ALERT` line, and incident repeats count on their own incident's row. Lite and Dial keep 256 visits instead of 64, the probe window is 16, the PSRAM boards no longer reserve a 2.5 KB internal fallback table, and `visits status` adds `live_evictions`, `restored` and the listening state. *Survey / select network* keeps a paused radar paused (alert-free list listen), and the Room motion list no longer claims only the locked channel is listed in Dragon radar mode, which still sweeps every channel.
- Room motion fixes: opening it with the radar paused keeps the radar paused (the list comes from a Wi-Fi-beacon-only listen with no detections, alerts or BLE, which stops when you leave the screen by any route); it no longer leaves the radar on when another tool starts or the view is changed from USB or the web. The running screen no longer rebuilds under a finger, and its RECALIBRATE / TRY NEXT button waits for three no-data seconds in a row and changes at most every 3 seconds. With a channel lock or Hunt on, the list says only that channel can be heard. `csi start N` starts the entry `csi networks` printed and names it in the reply; plain `csi start` refuses while running, as before. The list header now says *Networks that gave motion data first, then strongest signal*.
- *Survey / select network* no longer leaves the radio in Wi-Fi survey mode (every Wi-Fi contact on the radar) after you leave its network and client lists; the previous mode, and a paused radar, come back.
- Hunt documentation no longer says reception is dedicated: a BLE target gets about two thirds of the cycle and a Wi-Fi target's channel about one third.

## 0.13.20

- Adds Find My Beeper under Attacks → BLE attacks, with a dedicated selection/result screen and confirmation before each request.
- Connects directly to a selected tracker; subscribes to FMNA/DULT responses, reports protocol rejection/completion and restores scanning. An owned AirTag beep was physically confirmed on 1.75C.
- Adds configurable, stable iBeacon UUID/major/minor/measured-power fields and copying from a selected advertisement.
- Applies the browser's displayed device selection before advertisement replay.

## 0.13.19

- Add the experimental non-C Waveshare AMOLED 1.75 port: corrected reset/audio wiring, RTC verification, microSD, full 466 px UI and a separate 16 MB web-flasher profile. Hardware testing is pending.

## 0.13.18 — Can Commander

- Adds Matthew Kukanich's original MK logo, a CAN-inspired paired radar sweep, circuit nodes and navy/silver/blue interface colors.
- Adds a dedicated clock with three time fields, date, hexadecimal clock-data bytes, differential-waveform animation and seconds marker.
- Adds a matching session timer with a one-minute perimeter indicator on all five boards.
- Appends theme 35 and watch 38 without moving saved selections or the optional personal-theme slot.


## 0.13.6 — Complete themes, locksport and community watches

- Adds DeFlock (theme 25, watch 28): supplied camera-raven artwork, navy/steel-blue menus and radar, viewfinder details, large 24-hour time and an optical seconds rim.
- Adds 0ct0’s Pig (theme 24, watch 27), an ASCII octopus radar/interface and a wandering pig with live 24-hour speech-bubble time, gaze changes and tap reactions.
- Adds a shared web-flasher page-visit counter at the top right. Counts begin with this release; previews only read the count.

- Adds DagNazty (theme 23, watch 26): white field, black accents, supplied skull, talon details and unique tapered analog hands on all four full boards.

- Adds Seeed Studio (theme 22, watch 25): original logo, lime/deep teal/white palette, leaf-circuit radar and unique Arabic analog watch across all four full boards.
- Adds an orbiting comet to TOOOL, TOOOL Dark, Covert and DMAC timing screens. Each ten-second lap follows elapsed attempt time; pause/open freezes it, resume continues and reset returns it to the top.

- Removes the white ValleyTech backing plate and uses its transparent silver mark on the radar. DMAC radar/watch/counter use a circular logo without white corners. M5Stack retains its supplied white circular artwork.

- Adds DMAC (theme 21, watch 24): original teal/pink logo, separate acrylic McTickler hands with copper inlays, full GUI colors and a Locksport Counter using START/PAUSE, SPLIT, OPEN and confirmed RESET.
- Adds Nyan Devices with a moving pixel cat/rainbow radar, Talking Sasquach with a portrait-head radar and cartoon character arms as watch hands, and unique Waveshare waveform, M5Stack modular hybrid and LAB5 digital watches. Themes 16–20 map to faces 19–23.
- Removes unbranded Neon analog/digital, Fairytale, Steampunk and Galaxy from swipe/USB selection. Their saved IDs 3–7 fall back to BWM; existing logo IDs stay stable.
- Adds HaleHound (theme 15, face 18), with both supplied logos, a pink/violet hellfire radar and animated flames on the analog watch. The bounded animation uses no per-frame allocation and redraws only two small flame regions between clock ticks.
- Adds GhostStrats with glowing purple slit eyes, faceted grey details and “Safety is an Illusion.”, plus N3rdsec with its original skull, black/white/gold palette and broad gold/silver analog hands. They append themes 13–14 and faces 16–17.
- Adds AWOK (neon paint drips/mushrooms), Baph0Mau5 (violet sigils/moon ornament), and WDGWARS (cyan/magenta world-map and radio motifs), each with original supplied artwork, matching analog watch and full GUI palette. These append theme indices 10–12 and face indices 13–15; previous saved indices stay intact.
- Adds Covert Instruments × McNally: black/white/silver radar and Locksport Timer, original supplied logos, distinct silver Reaper McTickler minute and short-hook hour profiles, and a separate 24-hour digital window.
- Applies each saved theme across menus, settings, dialogs, lists, clock setup, standard stopwatch, BLE Lab and radio tools. Shared palettes enforce readable foregrounds, secondary labels and action buttons. Detection-family colors remain meaningful, with dark contrast plates on light menus.
- Uses the supplied BWM2 logo alone, centered on black with a fade at boot, regardless of the selected theme. No device or theme names appear on the boot screen. Indexed artwork reduces flash use; original supplied source images are retained. The compact vector hands rotate without per-frame framebuffer allocation. Covert radar replaces its line/wedge sweep with the silver McTickler, drawn behind signal dots and labels.

- Adds Church of Malware: a monochrome circuit radar and full-emblem binary watch. White weighted bits around the unobstructed emblem show 12-hour H plus M/S; AM/PM sits with the hour.
- Removes AM/PM from every analog date. Existing digital 12-hour/24-hour behavior is preserved. Twenty-four selectable logo watches and twenty-six complete themes preserve existing valid saved indices.
- Studio verifies each theme preference by reading it back, avoiding dependence on a short USB acknowledgment that some boards delay.

- Adds TOOOL Dark across radar, analog watch, Locksport Timer and split log: near-black surfaces, red accents and soft white details. Its original logo sits in a circular inset; the light TOOOL option remains available.
- Adds a white/red TOOOL radar theme with the supplied logo and pin-tumbler details. Selecting it also selects a new 12-hour analog watch with Arabic numerals, red/dark hands and a machined cylinder motif. Existing theme and watch indices stay unchanged.
- With TOOOL, TOOOL Dark or Covert Instruments × McNally selected, Stopwatch becomes Locksport Timer: START/PAUSE, SPLIT, OPEN to record and stop at one timestamp, and confirmed RESET for the next attempt. The latest 50 splits are available in LOG; elapsed time excludes pauses and continues across page/theme/time changes.
- Touch and existing hardware secondary keys use OPEN in either TOOOL mode. Covert Instruments and DMAC also use OPEN; the remaining themes retain ordinary lap behavior. Results remain in RAM and reset on reboot or confirmed reset.
- Studio recognizes theme indices 6–21 and gates them to 0.13.6+. All four full boards share the theme, watch and timer; Lite remains unchanged.

## 0.13.5 — Clearer ValleyTech dial and larger digital time

- Replaces ValleyTech's cogwheels with a quiet black dial, all twelve Arabic numerals, the original gold VTS logo, and wider beveled gold/silver hands. ValleyTech no longer runs gear animation.
- Both digital faces use crisp native-size time glyphs more than twice the previous size, with repositioned seconds, AM/PM, date and ornaments. JCMK remains the sole 24-hour face.
- Compact digit-only fonts cover all three display sizes and are excluded from Lite. The bundled Montserrat font license accompanies every board package.
- Biscuit, Steampunk and the remaining clock designs retain their existing appearance and behavior.

## 0.13.4 — Themed watchmaking and 12-hour time

- Nine swipeable faces. All analog dials and the neon digital face use 12-hour time; only the JCMK military face uses 24-hour time. Face-name captions are replaced by original logos or drawn emblems.
- ValleyTech gains black/gold/silver sculpted clockwork with engraved rosettes, Biscuit Shop gains dark monochrome rotating gears, and new fairytale, brass steampunk and galaxy faces use detailed analog dials. BWM and the two neon designs remain available.
- Manual time setup uses a 1–12 hour wheel and AM/PM. Midnight/noon conversion is tested for all 24 hours; RTC and UTC storage remain unchanged.
- Animated mechanisms redraw only their changing region between seconds. All four full boards share the renderer; Lite remains radar-only. Existing automatic USB time sync and monotonic stopwatch behavior remain available.

## 0.13.3 — Pocket-watch faces and effortless local time

- Five saved, swipeable clock faces on Waveshare AMOLED, M5Stack StopWatch, Spotpear and XIAO: Atelier, Porcelain, Nocturne, Neon Circuit and Afterhours. The last two use cyberpunk palettes; three faces are analog and two digital. Lite remains radar-only.
- Connecting in Studio automatically sets local date, time and the current timezone offset. A single Sync my local time button refreshes it after travel or daylight saving changes.
- Settings → Clock & date explains automatic setup; manual setup uses date/hour/minute wheels and an advanced timezone editor. Invalid month/day combinations clamp safely. Clock faces hide routine detection banners while listening continues.
- Restyle the stopwatch as a restrained chronograph while preserving monotonic elapsed time, pause/resume, laps and hardware keys.

## 0.13.2 — Hardware-aware storage and clearer installation

- Remove SD menus, settings, command handlers, card prompts and logging/browser allocation from Waveshare AMOLED and M5Stack builds. Skip CSV formatting when SD logging is unavailable or disabled.
- Utilities → Saved files opens internal-flash captures on those boards. All four full boards gain Settings shortcuts for Capture studio and Saved captures. Spotpear and XIAO keep their real SD features; Lite remains radar-only.
- Add build guards against unsupported SD UI strings, and extend live scan-continuity checks to Utilities, saved files and Capture Studio.
- Publish current Waveshare GUI pictures, a GUI tour, hardware feature/storage tables, current update compatibility instructions and board-specific information in the web flasher. Existing partitions, badge and preferences are unchanged.

## 0.13.1 — Branded radar themes

- Added Valleytech (silver/cyan), Biscuit Shop (warm amber) and Marauder (black/red), each with the owner-supplied radar logo, on all four full boards.
- Theme selection is available in Settings → Theme & radar labels and the USB web tools. New choices are gated on older firmware. Existing theme indices, badge, preferences and partitions are preserved.
- Native-resolution logo assets avoid runtime scaling and retain the original source PNGs. Device-family colors, labels, sweep animation and background scanning are unchanged. Lite stays fixed green.
- Web gallery and theme guide show CRC-verified Waveshare renders; attribution records identify the supplied artwork separately from MIT application code.

## 0.13.0 — Four-board recon lab and clearer tools

- Rename Daily to Utilities, remove the on-device Badge editor shortcut, and put Attacks in the first Recon row with separate Wi-Fi and BLE lists. Keep browser Badge Studio.
- Bring eight modes, 29 timed radio tools, GATT, portal, connected-network and CSI workflows to Waveshare, M5Stack, Spotpear and XIAO. Scale controls and RAM captures to each board; Lite stays radar-only.
- Add persistent recon sessions with checked RCN1/PRB1/REL1 ZIP export, historical AP archives, volatile source-MAC controls and bounded reviewed recipes. Home cancels recipes and restores their previous radio mode.
- Add independent HID field/usage decoding and a cached-read GATT bridge for explicit owned-device sessions. Register the GATT server while disconnected before reconnecting the original peer.
- Compress the complete 40,333-prefix registry with a bounded CRC-checked decoder into PSRAM, preserving flash reserve. Keep all existing partitions, badges and preferences.
- Extend the web lab to all four full boards with version-aware controls, session/survey downloads, recipes, HID and bridge tools. Document actual limits and attribution.

## 0.12.0 — Continuous recon and shared notebook

- Keep both radios scanning through Hunt; visit every Wi-Fi channel despite loop jitter, then give the target extra dwell. Replace ordinary Pause controls with radio health.
- Continue receiving during badge upload, screenshots, history export and SD USB file transfers; keep transfer streams free of unsolicited alert text.
- Add a passive notebook to Waveshare, M5Stack, Spotpear and XIAO: 96 probe pairs, 96 complete BLE payloads, protocol metadata/counters, CSV snapshots and on-screen inspection.
- Add 40,333 factual IEEE MA-L prefixes in a deduplicated flash-only directory; reject randomized/local-address manufacturer claims.
- Expand Waveshare's 24 tools to 29 with iBeacon, Eddystone UID/telemetry, BTHome and a checked custom legacy advertising payload.
- Enforce at least 21% free application-slot capacity in packaged builds and reserve 21% of writable flash stores for future writes. Preserve partition offsets and existing badge/settings.
- Fix manifest-version gates for 0.11 and 0.12 factory/update images across all boards. Add public memory budgets and targeted scan-continuity checks.


## 0.11.1 — Connected-network diagnostics

- Add eight explicitly selected Wi-Fi profiles, DHCP/IP/gateway/DNS display, gateway ping, bounded local-subnet scans and CSV capture-library export on the Waveshare AMOLED.
- Restore radar on Home, Disconnect, failed join, connection loss and session expiry; keep network credentials out of responses and disable automatic connection.
- Add native controls and version-gated web controls. Retain the 0.11 detection/BLE lab, original badge, display settings and both filesystem layouts.
- Validate ICMP response identity/checksums/nonce, subnet bounds and 25,000 malformed packets, alongside the existing detector and web suites.


## 0.11.0 — Detection audit and Waveshare recon expansion

- Audit all 158 current SquachWatch table facts; add BWCDEVICE/BodyWorn, WatchGuard/Digital Ally, ShotSpotter, Chipolo, newer Tile, Vuzix and vendor clues. Remove generic ESP32-as-camera, Flipper-company-only and Meta-Quest-as-glasses false positives.
- BLE Lab: central writes with/without response, unsubscribe and active subscriptions, MTU control, explicit pairing/passkey/numeric comparison, bond controls, friendly UUID/protocol details, HID report-layout parser, profile deletion, timed legacy advertisement/address replay and supported tracker sound requests.
- Wi-Fi analysis: raw-SSID probe inventory, EAPOL message/PMKID/SAE counters, eight capture filters, selected-AP scope and configurable channel plans. Stopping a capture restores the previous listening mode.
- Timed local portal with captive DNS, optional checked HTML template, explicit probe-SSID selection and bounded flash-saveable submission logs.
- Experimental passive CSI signal monitor: fixed LLTF layout, 30-second calibration, sample-rate/quality checks, bounded queue/history and Stop/Home cleanup.
- Desktop controls, round-screen menus, parser/transport tests, provenance ledger and explicit feature comparison. Flash layout and saved badge/settings are unchanged.

## 0.10.0 — Waveshare modes and radio toolkit

- Eight persistent listening modes with live switching, focused radar/audio and dedicated passive surveys.
- AP/client inventory, 24 bounded Wi-Fi/BLE transmission tools, freshness checks, explicit review, timeout and Stop/Home cleanup.
- 2 MB PSRAM capture studio; Radiotap Wi-Fi PCAP and raw BLE advertisement CSV; atomic flash saves and checked USB downloads.
- Persistent SSID playlists, local-source/CSA controls and on-device capture deletion. Menu allocations use PSRAM; advertised AP channels remain stable during adjacent-channel reception.
- Modes/toolkit touch screens and desktop controls. Existing GATT lab, badges, settings and storage layout preserved.
- Native packet/mode/capture tests and web protocol/0.10 compatibility checks. Hardware results and unavailable upstream features are explicit in the guides.


## 0.9.8 — Waveshare BLE Lab and 32 MB storage

- Original MIT BLE Lab: passive advertisement inspector, explicit GATT discovery/read, notification/indication monitoring, local event logs, saved DDG1 profiles, USB import/export and structural/value comparison.
- Local GATT peripheral emulation with readable/writable characteristics, notifications and descriptors; captured legacy advertisements when they fit. Stack-owned GAP/GATT/CCCD attributes are managed by NimBLE. Bond keys, protected access and proprietary behavior are not cloned.
- Waveshare AMOLED 1.75C now addresses 32 MB. The lower 16 MB partitions are unchanged; a separate 16 MB recon filesystem holds profiles and event logs. Update manifests exclude both filesystems and NVS. Fresh-install manifests initialize both.
- Touch Tools → Recon → BLE Lab and matching USB browser controls. Home/Stop releases the connection/emulator and restores the previous radar state. Other boards remain on their existing 8/16 MB layouts.
- Includes the 0.9.6 detection/radar and 0.9.7 badge improvements below.


## 0.9.7 — Badge upload repair and BWM stock badge

- Serialize Bluetooth scanner changes on its host task. Reproduced and fixed a NimBLE scan-result double-free when USB badge upload paused reception on the Waveshare AMOLED.
- Repeat cumulative USB acknowledgments during an idle transfer to recover Windows native USB stalls without resending image bytes. Keep checksum validation, the inactivity timeout, and atomic replacement of the previous badge.
- Include the centered BWM stock badge in full-board firmware and the studio. Size the visible silhouette for the round screen; preserve existing custom badges and the original source PNG.
- Add optional three-line text with size, vertical position, color and an outline, rendered into both the device upload and PNG download. A failed automatic clock sync no longer disconnects the badge editor.
- Accept the 0.9.6 single-screen radar-status response during studio connection, while retaining compatibility with older paged firmware. Retry stalled read-only USB settings queries.

## 0.9.6 — Axon priority and one-screen radar

- Route all AXEOFF company/service/address matches, including custom UUID and random-address matches, through the reserved Axon receive queue and first-hit alerts. Include SquachWatch Axon name/address signatures in that path. Preserve the evidence specificity in details.
- Use a full 100/100 ms passive BLE window and remove the active-scan result cap. Protect live priority contacts from lower-priority insertions under tracker crowds.
- Remove radar pagination on every board. Plot every retained visible contact, label Axon first and then cameras/ALPR/glasses/drones/Flipper. Keep trackers as small, silent dots; touch reveals their label/leader without displacing Axon.
- Use compact family-colored notification bubbles, a bounded priority queue, and Axon sound preemption. Trackers only alert when explicitly watched. Keep ignore, snooze, quiet, family switches and cooldowns.
- Add regression coverage for AXEOFF matching, first-hit alerts, 384-contact tracker crowds, tap selection, notification ordering and sound ordering.

## 0.9.5 — Refined Lite radar

- Increase Lite device names from 8 to 12 pixels, with slim two-line callouts and four targets per automatically cycling page. Enlarge radio status, simplify the footer and strengthen label-position stability.
- Replace the dense grid and thick bezel with fine range rings, segmented arcs, edge ticks and a center reticle. Cache the static artwork in 115 KB of PSRAM; raise the animation cap from eight to twelve updates per second.
- Keep the full boards' six-target layout, shared detection and device colors unchanged. Extend native checks to cover every contact across four-target pages and collision-free larger labels inside the round panel.

## 0.9.4 — Waveshare 1.28 Lite

- Add the non-touch Waveshare ESP32-S3-LCD-1.28 with 16 MB flash, 2 MB quad-SPI PSRAM, a GC9A01 panel and CH343 serial diagnostics. Select SPI3/HSPI explicitly for display initialization.
- Boot directly into a fixed, full-brightness radar. Share the current signature engine, Axon priority, RSSI tracking, family colors, labels and renderer with the full boards; cycle extra target pages every seven seconds.
- Exclude menu, touch, audio, badge and wearable implementations. Ignore old full-UI preferences, disable persistent history, and reject commands that pause scanning or enter unavailable modes.
- Use an 11.5 KB internal display tile and an eight-frame-per-second animation limit, with stable geometry across tiles. Add Lite recovery instructions, native paging tests, exact USB capability checks and the fifth flasher/CI profile.

## 0.9.3 — Axon reception and first-hit alerts

- Add saved Axon priority under Tools → Detectors: registered vendor evidence alerts on its first observation, including when other alerts require strong confidence. Respect quiet/ignore/snooze/family controls and cooldowns.
- Reserve receive capacity for registered Axon signals and drain those packets first. Prevent older ordinary packets from rolling a contact's state backward.
- Start with BLE; alternate 2.2-second phases and plan an eleven-channel Wi-Fi sweep at 200 ms dwell. Dedicated Hunt retains its radio lock.
- Keep public address evidence from empty advertisements, complete Axon fields before damaged tails, and Wi-Fi source evidence despite malformed information elements. Surface broad AXEOFF partial-UUID/random-address patterns as weak clues without assigning them a vendor identity.
- Add per-signature reception, alert, queue-drop and latency diagnostics through `axon status`, host transport/fuzz tests and six additional on-device checks. Shared by all four board profiles.

## 0.9.2 — Seeed XIAO Round Display

- Add an 8 MB XIAO ESP32-S3 + Seeed Round Display profile with GC9A01 LCD, buffered CHSC6X touch/BOOT input, BM8563 RTC and shared-SPI microSD. Preserve existing card files; keep logging/capture opt-in.
- Add native 240-pixel fonts/logo, full-frame PSRAM drawing, 240-pixel Badge Studio encoding and exact USB/manifest board identity. Visual alerts and RSSI hunting work without an onboard speaker.
- Extend the web flasher, release checks, CI, hardware/SD guide and attributions to all four boards. Test 240-pixel badges and rotation along with existing detection fixtures.
- Use 127-byte badge upload chunks and separated acknowledgements to avoid observed USB transfer stalls; verify CRC failure/interruption preserves the previous badge.

## 0.9.1 — Manual orientation, responsive touch and device colors

- Use saved 0°/90°/180°/270° display orientation on every board. Remove automatic rotation, calibration and motion polling; clear old Auto preferences on update. Match touch coordinates to the chosen angle.
- Buffer M5Stack touch transitions and timestamped hardware keys at 100 Hz so short presses survive a radar redraw. Use persistent PSRAM display buffers on its synchronous M5GFX path to reduce repeated drawing and free internal memory.
- Give all 26 device families distinct RGB565 colors shared by dots, leaders and labels across all three themes. Use opaque dark label plates, stronger leaders and dark marker outlines for contrast; retain hollow/segmented markers and explicit last-seen text for weak/older evidence. Add an on-device color legend.
- Keep the stopwatch, RTC editor, web daily tools and existing detector behavior. Add family-color uniqueness/contrast checks alongside stopwatch/date/rotation tests.

## 0.9.0 — Stopwatch, clock and steady orientation

- Add a monotonic stopwatch with start/pause, guarded reset, 50 recent split/total laps and background timing. Map M5Stack yellow/blue and Waveshare BOOT/short PWR; provide touch controls on every board.
- Add hardware RTC read/write with validation and readback, local date/time editing, fixed UTC offsets and USB clock configuration. Preserve UTC detection history and keep timing independent of wall-clock changes.
- Add filtered automatic rotation with a 1.2-second stable hold, flat/diagonal/motion rejection, touch suppression and cooldown. Save fixed angles, current-orientation lock and upright calibration. Fresh installs remain upright/locked.
- Use bounded display-tile rotation buffers and matching touch transforms; add native model tests and web clock/rotation protocol tests.
- Update the flasher, daily-tools documentation and hardware attribution.


## 0.8.0 · StopWatch and Badge Studio

- Rename the repository to Dragon-Detector and update flasher, guide and source links.
- Add exact-board badge previews, whole-image fit by default, rotate/mirror, precise pan/nudge controls, preview-only alignment guides, reset and circular PNG export. USB locks the detected model and resolution.
- Validate flasher board names, partition offsets, image paths and erase policy; retain the independently pinned ESP Web Tools 10.4.0.
- Remove the pre-initialization StopWatch I²C bus scan, map CST820B coordinates to the native panel, and add bounded USB input diagnostics. Keep yellow/blue buttons and visible Tools/Home navigation; remove swipe-to-open across all profiles.
- Preserve detection, RSSI hunting, family tones and the 100% brightness/volume defaults with no dim/off timers. All 134 pinned reference signature facts retain recognition/radar coverage.

## 0.7.0 — radar themes, complete labels and recent signals

- Add persistent Green radar, Dragon Ball and Black/gold/red themes with animated sweep and pulsing live dots. Green is the default; all retain the BWM1 logo and RX/count/battery. Rings remain unnumbered and radius uses filtered RSSI.
- Restore labels and leaders by default for every plotted dot. Six targets per radar page keep text readable; every contact remains available across pages and in Targets. Tap labels to open evidence. Add matching USB web appearance controls.
- Retain intermittent classified signals for up to two minutes with explicit age and segmented stale markers. This changes display retention only, not alert or hunt freshness. Recent retention and labels are configurable.
- Recognize service identifiers in 16-bit, zero-extended 32-bit and exact Bluetooth Base 128-bit advertising fields. Preserve confidence rules, custom-UUID exclusions, payload offsets and malformed-packet boundaries.
- Add service-width, label-layout, pagination, stale-marker and USB preference fixtures. Update flasher compatibility, actual theme images and Flipper/Pineapple Pager reception guidance.

## 0.6.0 — radar, tracking and traffic evidence

- Replace the radar heading with the supplied BWM1 logo, retain RX/targets/battery, add dBm rings, sweep ticks, smoother marker movement and continuous age fading. Cache contact angles instead of recalculating trigonometry per marker/frame.
- Cap median samples at 10 Hz before elapsed-time smoothing so repeated packets cannot dominate RSSI. Hunt shows raw RSSI; its 24-second trace contains actual reception gaps.
- Improve disconnect retry filtering with a dedicated recent-frame cache and retain channel/reason evidence. Detect both changing-address BLE bursts and rapid pairing payload changes, with bounded tables, duplicate suppression and cooldowns.
- Add Radio Activity, a radar warning banner, per-contact traffic evidence and a version-gated web shortcut. Update flasher compatibility, documentation, logo attribution and screenshots.

## 0.5.1 — diagnostic capture hardening

- Diagnostic screenshots now mirror an ordinary display refresh, including overlays, instead of constructing a temporary LVGL display context. This avoids the path active during one observed panic reset in 0.5.0; the precise original panic cause was not captured.
- USB image/file output uses bounded, paced writes and a larger transmit queue. Screenshots report a CRC32 and transfer failure explicitly. Runtime diagnostics retain the capture stage across a restart.
- Restore the independently pinned ESP Web Tools 10.4.0 loader after a firmware-version replacement changed its URL. Installation stays disabled if the component has not loaded or the browser lacks USB support.

## 0.5.0 — complete signature audit and radar visibility

- Audit every table entry at SquachWatch-CYD commit `a6167db`: 97 address patterns, 15 services, seven companies, seven exact names and eight SSID prefixes. Add per-entry recognition and radar tests plus runtime-predicate fixtures.
- Show first valid candidates independently of audible-alert confidence. Hollow dots mark weak clues; all families, including iBeacon, are on for fresh installs. Keep repeat evidence for ordinary alerts.
- Add missing shared-vendor, local-address, bare-service, battery-name, Apple pairing-size and changed-MAC Pwnagotchi clues with explicit uncertainty. Match six disconnect frames in three seconds, including changing source addresses.
- Expand contacts from 160 to 384 in PSRAM. Use an identity-checked lookup cache, indexed packet pool, bounded radio-processing batches, binary-search vendor lookups, paged lists and cached O(n log n) radar ordering. Remove the 60-dot cap.
- Add Targets shortcut, quick quiet toggle, radio-health screen, optional active BLE scan responses and stale Wi-Fi hunt channel searching. Fix traffic-burst radar/audio routing and stale list selection after slot reuse.
- Preserve display defaults, maximum-volume support, existing badge storage and update partition layout.

## 0.4.0 — detection and audio

- Add detector families, Remote ID, persistent history, watch/ignore/snooze controls, Dragon Hunt and training fox.
- Add 26 unique RTTTL melodies, configurable USB tone editor, Axon heartbeat and signal-dependent hunt feedback; support speakers across three board adapters.

## 0.3.1 — USB badge transfer fix

- Reserve a 4096-byte USB receive queue before serial startup. The default 256-byte queue dropped data from the original 1024-byte image chunks on a real Waveshare 1.75C.
- Pace browser uploads in acknowledged 128-byte chunks, also compatible with existing 0.3.0 firmware.
- Add transfer tests covering the original queue capacity, ACK pacing, a partial final chunk and device-error handling.

## 0.3.0 — daily badge development release

- Unified the application across Spotpear JC3636W518, Waveshare 1.75C and M5Stack StopWatch C152.
- Added browser crop/zoom/center/fit and CRC-verified, rollback-preserving USB badge upload; persisted image and startup mode; idle dimming and slow pixel shift.
- Added Axon company/services, Samsung SmartTag, Flock accessory/strict probe and Biscuit composite evidence; reduced vendor/service false positives and required fresh repeat evidence.
- Added median/time-based RSSI filtering, stability/trend information, dedicated target listening and stale-target status; preserved random-address identity boundaries.
- Added board-specific factory/update web flashing, release checksums, native/parser/browser protocol checks and GitHub Actions/Pages deployment.
- Applied MIT to the owner's current original code. Retained historical GPL releases and third-party notices; excluded the GPL audio decoder from current builds; used a pinned Apache-2.0 Waveshare CO5300 driver.

Physical board and controlled field validation remain necessary; see `docs/VALIDATION.md`.
