# Waveshare P4 Knob AMOLED 1.75X

The Waveshare P4 Knob is an official Dragon Detector hardware option on its own beta release channel. Install **0.14.18 Beta 2** using the [web flasher](https://valleytech-dragon-detector.pages.dev/?board=waveshare_p4_knob#install). It is for the **ESP32-P4 revision 3.x** knob with the 466 × 466 AMOLED, 32 MB flash, microSD and onboard ESP32 wireless coprocessor. [Waveshare hardware documentation](https://docs.waveshare.com/ESP32-P4-Knob-Touch-AMOLED-1.75X)

- **Launcher.** Turn the knob to move through animated cards. Tap a card to open it. Swipe up from the bottom of the radar for the launcher. The same gesture goes back from other screens.
- **Music.** Copy your MP3 or WAV files to `/music` on a FAT32 microSD card. Select a track from Music or SD Files. Turn the knob during playback to adjust volume.
- **Voice Recorder.** Record WAV files to `/recordings` and watch the live input level. Stop recording before turning off the board or transferring files.
- **USB Disk.** Use the native USB orientation to transfer files to and from microSD. Eject the drive on the computer before choosing Done on the knob. The board remounts the card afterward.
- **Radio and nodes.** The onboard ESP32 provides passive Wi-Fi and Bluetooth radar. Biscuit Node and JCMK Node send observations to their respective cores. Use the matching mode for your core. The knob has no local GPS wardriving mode.

**Portal and Room Motion are pending.** The beta uses Espressif’s runtime loaded into the radio coprocessor’s RAM at boot. The separate beta has its own feature list and validation record. [Beta 2 release notes](RELEASE-P4-0.14.12-BETA-2.md)

Use native USB for Update. If the computer only shows a CH343 serial bridge, reverse the USB-C plug at the knob. Update verifies the running board and app slot, then writes only that app slot. Fresh installation erases internal settings, saved artwork and files. The microSD is not part of the flash image. Before writing, the web flasher checks the chip revision, the flash capacity and the checksum of every file.

0.14.18 carries the fixes from the 0.14.17 code review: a later `node stop` cancels a pending node resume, the radar resumes after a node started in standby or during a recipe restore, a refused sleep or power-off turns SD event logging back on, and a tone cut off by file playback leaves the player idle. [0.14.18 release notes](RELEASE-0.14.18.md). The release build and host checks do not establish physical acceptance of this version.
