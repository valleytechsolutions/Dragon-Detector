"""Build matching board images and ESP Web Tools manifests; never use device dumps."""
from pathlib import Path
import argparse, csv, hashlib, json, os, re, shutil, subprocess, sys, zipfile
from flash_budget import report as flash_report
ROOT=Path(__file__).resolve().parents[1]
BOARDS={'waveshare_c5_169':('Waveshare ESP32-C5-Touch-LCD-1.69','spotpear'),'waveshare_206':('Waveshare ESP32-S3-Touch-AMOLED-2.06','waveshare-amoled-206'),'waveshare_143c':('Waveshare ESP32-S3-Touch-AMOLED-1.43C','waveshare-amoled-143c'),'guition_185_beta':('Guition / Surenoo JC3636W518 Beta 1','spotpear'),'waveshare_185b':('Waveshare ESP32-S3-Touch-LCD-1.85B','waveshare-lcd-185b'),'watcher':('Seeed SenseCAP Watcher','seeed-watcher'),'m5dial':('M5Stack Dial','m5stack-dial'),'lilygo_175':('LilyGo T-Display-S3-AMOLED-1.75','lilygo-amoled-175'),'elecrow_21':('Elecrow CrowPanel 2.1 Rotary','elecrow-rotary-21'),'waveshare_175_gps':('Waveshare ESP32-S3-Touch-AMOLED-1.75-G','waveshare-amoled-175'),'waveshare_175':('Waveshare ESP32-S3-Touch-AMOLED-1.75','waveshare-amoled-175'),'spotpear':('Spotpear JC3636W518','spotpear'),'waveshare':('Waveshare ESP32-S3-Touch-AMOLED-1.75C','waveshare-amoled'),'stopwatch':('M5Stack StopWatch C152','m5stack-stopwatch'),'xiao_round':('Seeed XIAO ESP32-S3 + Round Display','xiao-round'),'waveshare_lite':('Waveshare ESP32-S3-LCD-1.28 Lite','waveshare-lite')}
VERSION=re.search(r'#define DRAGON_VERSION "([0-9.]+)"',(ROOT/'firmware/include/dragon_version.h').read_text()).group(1)
BOARDS['chain_captain']=('M5Stack Chain Captain C160','m5stack-chain-captain')
DEVELOPMENT_BOARDS=('chain_captain',)

def run(*args):subprocess.run([sys.executable,*args],cwd=ROOT,check=True)
def build(board,skip):
    if not skip:run('-m','platformio','run','-e',board)
    build=ROOT/'.pio/build'/board;out=ROOT/'web/firmware'/board;out.mkdir(parents=True,exist_ok=True)
    core=Path(os.environ.get('PLATFORMIO_CORE_DIR',Path.home()/'.platformio'))
    packages=Path(os.environ.get('PLATFORMIO_PACKAGES_DIR',core/'packages'))
    partition=ROOT/'hardware'/BOARDS[board][1]/'partitions.csv'
    entries={row[0].strip():row for row in csv.reader(partition.read_text().splitlines()) if row and not row[0].startswith('#')}
    app_offset=int(entries['app0'][3],0);fs_offset=int(entries['spiffs'][3],0);fs_size=int(entries['spiffs'][4],0)
    if board in ('waveshare','waveshare_c5_169'):
        # PlatformIO chooses the last filesystem partition, which is recon.
        # Build the legacy badge image explicitly at its unchanged size.
        mk=packages/'tool-mklittlefs'/('mklittlefs.exe' if os.name=='nt' else 'mklittlefs')
        if board=='waveshare_c5_169' and not mk.exists():
            mk=Path.home()/'.platformio/packages/tool-mklittlefs'/('mklittlefs.exe' if os.name=='nt' else 'mklittlefs')
        subprocess.run([str(mk),'-c',str(ROOT/'firmware/data'),'-b','4096','-p','256','-s',str(fs_size),str(build/'littlefs.bin')],check=True)
    else:run('-m','platformio','run','-e',board,'-t','buildfs')
    assert (build/'firmware.bin').stat().st_size<=int(entries['app0'][4],0),'Firmware exceeds partition'
    assert (build/'littlefs.bin').stat().st_size==fs_size,'Filesystem size mismatch'
    sources={'bootloader.bin':build/'bootloader.bin','partitions.bin':build/'partitions.bin','firmware.bin':build/'firmware.bin','littlefs.bin':build/'littlefs.bin','boot_app0.bin':packages/'framework-arduinoespressif32/tools/partitions/boot_app0.bin'}
    for name,path in sources.items():
        assert path.is_file(),path
        shutil.copyfile(path,out/name)
    # Each standalone board ZIP also carries the embedded fonts' license.
    shutil.copyfile(ROOT/'docs/licenses/Montserrat-OFL.txt',out/'FONT-LICENSE.txt')
    shutil.copyfile(ROOT/'docs/licenses/Unscii-NOTICE.txt',out/'ASCII-FONT-NOTICE.txt')
    shutil.copyfile(ROOT/'docs/licenses/ESP32DualBandWardriver-LICENSE.txt',out/'ESP32DualBandWardriver-LICENSE.txt')
    if board=='chain_captain':
        shutil.copyfile(ROOT/'hardware/m5stack-chain-captain/README.md',out/'BOARD-STATUS.txt')
        with (out/'BOARD-STATUS.txt').open('a',encoding='utf-8') as status:
            status.write(f'\n\nDragon Detector {VERSION}: fixes from the 0.14.17 code review, on top of the 0.14.17 BLE workflows and session controls. Earlier port hardware checks remain documented above; physical acceptance of this updated build is pending.\n')
        for file in (ROOT/'third_party/m5stack-chain').iterdir():
            if file.is_file():shutil.copyfile(file,out/file.name)
    if board=='waveshare_206':
        (out/'BOARD-STATUS.txt').write_text(
            f'Dragon Detector {VERSION} for Waveshare ESP32-S3-Touch-AMOLED-2.06.\n'
            '410 x 502 AMOLED, FT3168 touch, 32 MB flash, 8 MB PSRAM. Native portrait and landscape layouts.\n'
            'Full application with native rectangular radar, clocks, menus and badges, ES8311 sound, PCF85063 RTC, AXP2101 battery and microSD.\n'
            'Theme Studio support for rectangular displays is deferred.\n'
            'Fresh installation is required when replacing the factory demo. Updates require this exact board profile.\n'
            'Clock-first interface: BOOT or swipe up opens Command; swipe left/right selects an app, tap opens it.\n'
            'MP3/WAV speaker playback from /music; ES7210 WAV recordings in /recordings. No integrated GPS or IMU application.\n'
            'https://valleytech-dragon-detector.pages.dev/guides/WAVESHARE-AMOLED-206.html\n',encoding='utf-8')
        shutil.copyfile(ROOT/'third_party/waveshare-206/NOTICE.md',out/'BOARD-NOTICE.md')
        shutil.copyfile(ROOT/'third_party/waveshare-206/LICENSE',out/'BOARD-LICENSE.txt')
        for name in ('UPSTREAM.md','LICENSE'):
            shutil.copyfile(ROOT/'lib/es8311'/name,out/('ES8311-'+name))
        helix=ROOT/'hardware/spotpear/lib/ESP8266Audio/src/libhelix-mp3'
        with zipfile.ZipFile(out/'helix-mp3-source.zip','w',zipfile.ZIP_DEFLATED) as source:
            for file in sorted(helix.rglob('*')):
                if file.is_file():source.write(file,'libhelix-mp3/'+file.relative_to(helix).as_posix())
            for name in ('firmware/include/p4_mp3_alloc.h','tools/waveshare206_media.py'):
                source.write(ROOT/name,name)
            source.write(ROOT/'LICENSE','DRAGON-MIT-LICENSE.txt')
        shutil.copyfile(ROOT/'LICENSE',out/'DRAGON-MIT-LICENSE.txt')
        shutil.copyfile(helix/'RPSL.txt',out/'HELIX-RPSL.txt')
        (out/'HELIX-NOTICE.txt').write_text(
            'Helix DNA Client technology included. Copyright (c) RealNetworks, Inc., 1995-2002. All rights reserved.\n'
            'Source and licenses: helix-mp3-source.zip. The decoder is built from the vendored ESP8266Audio source.\n'
            'The forced-include allocation adapter places decoder state in PSRAM; the decoder source is unchanged.\n',encoding='utf-8')
    if board=='waveshare_c5_169':
        (out/'BOARD-STATUS.txt').write_text(
            f'Dragon Detector {VERSION} for Waveshare ESP32-C5-Touch-LCD-1.69.\n'
            '240 x 280 ST7789V2 LCD, CST816S touch, 16 MB flash, 4 MB PSRAM, PCF85063 RTC and ES8311 audio.\n'
            'Full shared application: Wi-Fi and Bluetooth tools, BLE Lab, captures, Biscuit/JCMK nodes, themes, badge, clocks and timers.\n'
            'No USB HID/BadUSB: the C5 USB controller supports serial/JTAG only. No microSD socket.\n'
            'Full-panel analog OR digital watch faces; swipe up from the lower half to return, horizontally to change faces.\n'
            'Updated build passed compilation and native rendering; physical acceptance of this update is pending.\n'
            'Update preserves the existing C5 1.69 settings and files. Fresh installation is needed for the factory demo.\n',encoding='utf-8')
        for name in ('UPSTREAM.md','LICENSE'):
            shutil.copyfile(ROOT/'lib/es8311'/name,out/('ES8311-'+name))
    if board=='waveshare_143c':
        (out/'BOARD-STATUS.txt').write_text(
            'Waveshare ESP32-S3-Touch-AMOLED-1.43C / 1.43C-EN, 466 x 466, 8 MB flash, 8 MB PSRAM.\n'
            'CO5300 display, CST820 touch and ES8311 speaker. Physical validation pending.\n'
            'Not compatible with the original 16 MB 1.43 / 1.43-B or any 1.75 profile.\n'
            '3.94 MiB shared internal storage. No SD slot, hardware RTC or GPS.\n'
            'Use Fresh installation for factory firmware or another profile. Update requires this exact 0.14.7+ layout.\n'
            'Clock setup uses USB or saved Wi-Fi after full power loss.\n'
            'https://valleytech-dragon-detector.pages.dev/guides/WAVESHARE-AMOLED-143C.html\n',encoding='utf-8')
        for name in ('NOTICE.md','LICENSE'):
            shutil.copyfile(ROOT/'third_party/waveshare-143c'/name,out/('DISPLAY-'+name))
        for name in ('UPSTREAM.md','LICENSE'):
            shutil.copyfile(ROOT/'lib/es8311'/name,out/('ES8311-'+name))
    if board=='guition_185_beta':
        (out/'BOARD-STATUS.txt').write_text(
            'BETA 1: Guition / Surenoo JC3636W518, 360 x 360, 16 MB flash, PSRAM.\n'
            'Physically UNVERIFIED. This separate target needs testing on the affected board.\n'
            'Explicit manufacturer initialization: Guition-JC/Guition dbadb44943658338602c5f5a584b2af026fb32da, 184 commands, 20 MHz QSPI.\n'
            'A bounded 3 MHz raw ID read is diagnostic only; it never selects a panel revision or another table.\n'
            'Do not use this profile on Waveshare 1.85B/1.85C/AMOLED hardware. Stable Spotpear keeps its original driver.\n'
            'Back up factory firmware first. Use Fresh installation when changing from another profile.\n'
            'Run display hardware over USB and report both GUITION_DISPLAY and GUITION_ID lines with physical results.\n'
            'Display, colors, touch, SD, radio, audio and power behavior remain physically unverified for this beta.\n',encoding='utf-8')
        for name in ('SOURCE.md','NOTICE','LICENSE-APACHE-2.0.txt','LICENSE-MIT.txt','SHA256SUMS.txt'):
            shutil.copyfile(ROOT/'third_party/guition-jc3636w518'/name,out/('DISPLAY-'+name))
    if board=='elecrow_21':
        shutil.copyfile(ROOT/'docs/licenses/Arduino-GFX-license.txt',out/'DISPLAY-LICENSE.txt')
        (out/'BOARD-STATUS.txt').write_text(
            'EXPERIMENTAL: Elecrow CrowPanel 2.1 Rotary, 480 x 480, 16 MB flash.\n'
            'Initial display, rotary, scan and clock/timer checks passed on one physical unit.\n'
            'Extended touchscreen coverage and field testing remain.\n'
            'Use Fresh installation for the factory demo or another board profile.\n'
            'https://valleytech-dragon-detector.pages.dev/guides/ELECROW-ROTARY-21.html\n',encoding='utf-8')
    if board=='watcher':
        drivers=ROOT/'hardware/seeed-watcher/lib/WatcherDisplay'
        for notice in [drivers/'NOTICE.md',*drivers.glob('*LICENSE*')]:
            shutil.copyfile(notice,out/('WATCHER-'+notice.name))
        (out/'BOARD-STATUS.txt').write_text('BETA: Seeed SenseCAP Watcher, 412x412, 32 MB flash, 8 MB PSRAM.\nDisplay, RTC retention, SD vendor pack and 579-packet Wi-Fi capture verified. Touch and revised rotary controls confirmed by the owner on 0.13.35. Hold opens menu; turn navigates; short click selects. Battery calibration and extended capture testing remain.\nExternal AT6668 GPS testing deferred. Do not attach UART GPS directly to shared I2C Grove.\nCamera, microphone recording and Himax AI are not enabled.\nUse Fresh installation for Seeed factory firmware; back up original ESP32 flash first.\nSee SEEED-WATCHER guide for wiring and validation.\n',encoding='utf-8')
    if board=='m5dial':
        (out/'BOARD-STATUS.txt').write_text('M5Stack Dial v1.1, 240x240, 8 MB flash, no PSRAM.\nDisplay, touch, ring, menus, radar actions and RTC restart checks passed on Dial v1.1.\nOriginal K130 is not physically tested. RTC retention requires its power supply.\nUse Fresh installation for factory firmware or any other profile. No SD pack.\nhttps://valleytech-dragon-detector.pages.dev/guides/M5STACK-DIAL.html\n',encoding='utf-8')
    if board=='lilygo_175':
        (out/'BOARD-STATUS.txt').write_text(
            'BETA: LILYGO T-Display-S3-AMOLED-1.75, round H0175Y003AM only.\n'
            'Display/touch baseline reported working; new RTC retention and SD require physical tests.\n'
            'PCF8563 RTC needs its backup supply. No speaker, onboard GPS or required SD pack.\n'
            'https://valleytech-dragon-detector.pages.dev/guides/LILYGO-AMOLED-175.html\n',encoding='utf-8')
    if board in ('waveshare_175','waveshare_175_gps'):
        (out/'BOARD-STATUS.txt').write_text(
            f'BETA: {BOARDS[board][0]}, 16 MB flash.\n'
            'Both non-C boards passed physical Wi-Fi/BLE SD capture and resource-pack readback checks on 0.13.39.\n'
            'GPS hardware acquired a fix and saved verified located CSVs. Moving routes and live authenticated uploads remain unverified.\n'
            'Use waveshare_175_gps only on the -G board with onboard LC76G.\n'
            'Standard waveshare_175 offers optional external NMEA GPS under SYSTEM > GPS setup, off by default. External receiver acquisition still needs hardware validation.\n'
            'RTC retention requires a powered backup supply: USB-only boards lose time when unplugged. A fresh GPS fix can recover an unset clock after power returns.\n'
            'FAT32 SD needs no asset pack. Stop sessions and wait for SAVED before card removal.\n'
            'Not compatible with the 32 MB 1.75C profile. Use Fresh installation for a new board.\n'
            'Installation and validation checklist:\n'
            'https://valleytech-dragon-detector.pages.dev/guides/WAVESHARE-AMOLED-175.html\n',encoding='utf-8')
    if board=='waveshare_185b':
        (out/'BOARD-STATUS.txt').write_text(
            'Waveshare ESP32-S3-Touch-LCD-1.85B, 360 x 360, 16 MB flash, 8 MB PSRAM.\n'
            'Dedicated profile: not interchangeable with 1.85, 1.85C, AMOLED 1.75 or Spotpear.\n'
            'FAT32 microSD is preferred for supported logs, profiles and captures. Install the SD lookup pack for IEEE vendor and BLE UUID/company names; radar detection works without those labels.\n'
            'External UART GPS is off by default. Wardrive appears only while enabled with recent valid NMEA data.\n'
            'J8 is SH1.0, not standard Grove: pin1 RX44, pin2 TX43, pin3 3.3V, pin4 GND. Use compatible logic and supply.\n'
            'PWR is hardware-controlled. RTC retention requires a connected, charged battery.\n'
            'See the hardware guide for physical validation and remaining GPS/field limits.\n'
            'https://valleytech-dragon-detector.pages.dev/guides/WAVESHARE-LCD-185B.html\n',encoding='utf-8')
        for name in ('NOTICE.md','LICENSE'):
            shutil.copyfile(ROOT/'third_party/waveshare-185b'/name,out/('DISPLAY-'+name))
        for name in ('UPSTREAM.md','LICENSE'):
            shutil.copyfile(ROOT/'lib/es8311'/name,out/('ES8311-'+name))
    filesystem_segments=[('littlefs.bin',fs_offset)]
    if board=='waveshare':
        # A second independent LittleFS. Updates NEVER write either filesystem.
        recon_offset=int(entries['recon'][3],0);recon_size=int(entries['recon'][4],0)
        assert (recon_offset,recon_size)==(0x1000000,0x1000000)
        empty=ROOT/'.work/recon-factory';empty.mkdir(parents=True,exist_ok=True)
        assert not list(empty.iterdir()),'Recon factory source must be empty'
        mk=packages/'tool-mklittlefs'/('mklittlefs.exe' if os.name=='nt' else 'mklittlefs')
        subprocess.run([str(mk),'-c',str(empty),'-b','4096','-p','256','-s',str(recon_size),str(out/'reconfs.bin')],check=True)
        filesystem_segments.append(('reconfs.bin',recon_offset))
    segments=[('bootloader.bin',0x2000 if board=='waveshare_c5_169' else 0),('partitions.bin',0x8000),('boot_app0.bin',0xe000),('firmware.bin',app_offset)]
    for mode in ('factory','update'):
        selected=segments+(filesystem_segments if mode=='factory' else [])
        manifest={'name':f'Dragon Detector — {BOARDS[board][0]} ({mode})','version':VERSION,'new_install_prompt_erase':True,'new_install_improv_wait_time':0,'builds':[{'chipFamily':'ESP32-C5' if board=='waveshare_c5_169' else 'ESP32-S3','parts':[{'path':name,'offset':offset} for name,offset in selected]}]}
        if board in ('waveshare_206','guition_185_beta','watcher','spotpear','waveshare_185b','waveshare_175','waveshare_175_gps','xiao_round','lilygo_175'):
            manifest['sdResources']={'schema':1,'required':False,'path':'resources/dragon-resources-v1-20261023.zip','placement':'/dragon/resources/vendors.ddr'}
            if board=='waveshare_185b':manifest['sdResources'].update(required=True,path='resources/dragon-resources-v1-20261103.zip')
        if board in ('waveshare_206','waveshare_c5_169'):manifest['build_revision']='Watch faces · December 2026'
        if board=='guition_185_beta':manifest.update(release_channel='beta',beta_iteration=1,hardware_validation='physically-unverified')
        if board=='chain_captain':manifest.update(release_channel='development',build_revision='Code review fixes',hardware_validation='prior-port-tested-updated-build-physical-check-pending')
        (out/f'{mode}.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    # A merged factory image is also provided for esptool/M5Burner-style tools.
    args=['-m','esptool','--chip','esp32c5' if board=='waveshare_c5_169' else 'esp32s3','merge-bin','-o',str(out/'factory-0x0.bin')]
    for name,offset in segments+filesystem_segments:args += [hex(offset),str(out/name)]
    run(*args)
    merged=(out/'factory-0x0.bin').read_bytes()
    for name,offset in segments+filesystem_segments:
        expected=(out/name).read_bytes();assert merged[offset:offset+len(expected)]==expected,(board,name)
    checks=[]
    for file in sorted(out.glob('*.bin')):
        data=file.read_bytes();assert b'C:/Users/' not in data and b'C:\\Users\\' not in data, 'Private workstation path in image'
        if file.name=='firmware.bin' and board in ('waveshare_143c','waveshare','stopwatch','waveshare_lite','elecrow_21'):
            for prompt in (b'SD CARD',b'SD files',b'SD event logging:',b'Requires a mounted SD card',b'Insert FAT32 card',b'SD: this board has no card slot'):
                assert prompt not in data,(board,'Unsupported card UI in firmware',prompt)
        checks.append(f'{hashlib.sha256(data).hexdigest()}  {file.name}\n')
    (out/'SHA256SUMS.txt').write_text(''.join(checks),encoding='ascii')
    metadata={'version':VERSION,'board':board,'name':BOARDS[board][0],'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip(),'source_dirty':bool(subprocess.check_output(['git','status','--porcelain','--untracked-files=normal'],cwd=ROOT,text=True).strip()),'filesystem_offset':fs_offset,'filesystem_size':fs_size,'factory_resets_badges':True,'update_preserves_nvs_and_filesystem':True}
    metadata['hardware_validation']='dial-v11-display-controls-rtc-restart-verified' if board=='m5dial' else 'lilygo-baseline-reported-rtc-sd-pending' if board=='lilygo_175' else 'initial-unit-verified' if board=='elecrow_21' else 'new-sd-gps-features-pending' if board in ('waveshare_175','waveshare_175_gps') else 'existing-profile'
    if board in ('waveshare_206','guition_185_beta','watcher','spotpear','waveshare_185b','waveshare_175','waveshare_175_gps','xiao_round','lilygo_175'):
        metadata['hardware_validation']='sd-resource-beta-unverified'
        metadata['sd_resources']={'schema':1,'required':False,'snapshot':20261023}
        if board=='waveshare_185b':metadata['sd_resources'].update(required=True,pack_date=20261103,ble_labels_snapshot=20261103,compiled_registry=False)
    if board=='watcher':metadata['hardware_validation']='display-rtc-sd-controls-verified'
    if board=='waveshare_185b':metadata['hardware_validation']='185b-display-touch-sd-rtc-restart-verified'
    if board=='guition_185_beta':metadata.update(release_channel='beta',beta_iteration=1,hardware_validation='physically-unverified',display_source='Guition-JC/Guition@dbadb44943658338602c5f5a584b2af026fb32da',display_commands=184,display_qspi_hz=20000000,display_id_probe_hz=3000000,display_id_autodetection=False)
    if board=='waveshare_143c':metadata['hardware_validation']='physically-unverified'
    if board=='waveshare_206':metadata['hardware_validation']='display-rtc-sd-mp3-passive-radio-verified-touch-recorder-acceptance-pending'
    if board in ('waveshare_206','waveshare_c5_169'):metadata['build_revision']='watch-faces-20261204'
    if board=='waveshare_c5_169':metadata['hardware_validation']='prior-port-tested-updated-build-physical-check-pending'
    if board=='chain_captain':metadata.update(release_channel='development',build_revision='review-fixes-0.14.18',hardware_validation='prior-port-tested-updated-build-physical-check-pending')
    metadata['flash_size']=0x2000000 if board in ('waveshare_206','watcher','waveshare') else 0x800000 if board in ('waveshare_143c','m5dial','xiao_round') else 0x1000000
    metadata['memory']=flash_report(entries,(build/'firmware.bin').stat().st_size,metadata['flash_size'])
    (out/'memory-budget.json').write_text(json.dumps(metadata['memory'],indent=2)+'\n',encoding='utf-8')
    if board=='waveshare':metadata.update(recon_offset=recon_offset,recon_size=recon_size,update_preserves_recon=True)
    (out/'build-info.json').write_text(json.dumps(metadata,indent=2)+'\n',encoding='utf-8')
    bundle=out/f'dragon-detector-{board}.zip'
    with zipfile.ZipFile(bundle,'w',zipfile.ZIP_DEFLATED) as archive:
        for file in sorted(out.iterdir()):
            if file.is_file() and (file.suffix!='.zip' or (board=='waveshare_206' and file.name=='helix-mp3-source.zip')):archive.write(file,file.name)
    with zipfile.ZipFile(bundle) as archive:
        assert archive.testzip() is None,'Corrupt board ZIP'
        assert archive.read('ESP32DualBandWardriver-LICENSE.txt')==(ROOT/'docs/licenses/ESP32DualBandWardriver-LICENSE.txt').read_bytes(),'Missing or altered node protocol notice'
        if board=='waveshare_206':
            for name in ('helix-mp3-source.zip','HELIX-RPSL.txt','HELIX-NOTICE.txt','BOARD-NOTICE.md','BOARD-LICENSE.txt','BOARD-STATUS.txt'):
                assert archive.read(name)==(out/name).read_bytes(),f'Missing or altered package source/notice: {name}'
        if board=='guition_185_beta':
            for name in ('DISPLAY-SOURCE.md','DISPLAY-NOTICE','DISPLAY-LICENSE-APACHE-2.0.txt','DISPLAY-LICENSE-MIT.txt','DISPLAY-SHA256SUMS.txt','BOARD-STATUS.txt'):
                assert archive.read(name)==(out/name).read_bytes(),f'Missing or altered beta notice: {name}'
        if board=='waveshare_185b':
            for name in ('DISPLAY-NOTICE.md','DISPLAY-LICENSE','ES8311-UPSTREAM.md','ES8311-LICENSE'):
                assert archive.read(name)==(out/name).read_bytes(),f'Missing or altered package notice: {name}'
        if board=='waveshare_143c':
            for name in ('DISPLAY-NOTICE.md','DISPLAY-LICENSE','ES8311-UPSTREAM.md','ES8311-LICENSE','BOARD-STATUS.txt'):
                assert archive.read(name)==(out/name).read_bytes(),f'Missing or altered package notice: {name}'
    with (out/'SHA256SUMS.txt').open('a',encoding='ascii') as checksums:
        checksums.write(f'{hashlib.sha256(bundle.read_bytes()).hexdigest()}  {bundle.name}\n')
    print(f'PACKAGED {board}: {len(merged)} bytes, verified offsets and SHA-256')

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--board',choices=BOARDS,action='append');parser.add_argument('--skip-build',action='store_true');args=parser.parse_args()
    for board in args.board or [name for name in BOARDS if not name.endswith('_beta') and name not in DEVELOPMENT_BOARDS]:build(board,args.skip_build)
