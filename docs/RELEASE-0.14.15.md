# Dragon Detector 0.14.15

Fixes automatic Wi-Fi clock recovery, radar settings compatibility and access to saved radio captures.

- Refresh the clock-recovery timestamp after network initialization, preventing an immediate false timeout. Apply the existing low-memory Wi-Fi allowance to AMOLED 1.75C.
- Recognize the LockPickingDev theme in Radar Settings and report unsupported theme IDs clearly while retaining compatibility with existing device responses.
- Restore USB downloads for saved radio captures through a dedicated page linked from both web flashers. Downloads verify the device's CRC and the listed file size.

The LockPickingDev theme remains available across theme-capable hardware. Existing features, controls, theme identifiers, board-specific layouts, partitions and factory storage resources are retained. Beta and development hardware retain their current status; the separate Tuya T5-E1 contact-list beta is unchanged.

Validation includes the supported firmware builds, host clock-recovery tests, web regression tests, browser capture-download checks with simulated devices, and package integrity and storage-layout checks. These checks do not replace physical clock-recovery and USB-download testing on every board.
