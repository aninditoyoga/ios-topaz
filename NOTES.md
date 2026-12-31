# iOS 16 on topaz (Redmi Note 12 4G, SM6225) - working notes

## Agent handoff / active state

**Target:** Xiaomi Redmi Note 12 4G (`topaz` / `tapas`, Qualcomm **SM6225 "khaje"** / Snapdragon 685).  
**Origin:** Port of [dipa-studio/ios-sweet](https://github.com/dipa-studio/ios-sweet) (xnu-8796). Historical SM7150 logs removed; see `git log` if needed.  
**Head commit:** `522f6df` (`shim: print DTB address and magic before /memory scan`).

### Latest build (2026-12-31) — iOS 16.7.16 + Wi-Fi + `sweet_boottime` + Dynamic DDR Detection

- **🎉 Booted to `Settings → General → About` on Redmi Note 12 4G (`topaz`)** using `shim/out/shim-boot-0952b.img` (non-console, `sweetfb_noconsole=1`) + `~/ios-topaz-work/ios16-root-clean.simg`.
  - Name: `iPhone`, iOS Version: `16.7.16` (`20H392`), Model Name: `iPhone X`, Capacity: `17 GB`, Available: `4 GB`.
- **Dynamic DDR detection in `shim/` (verified on hardware, commits `2446f36`, `a7766a6`, `522f6df`):**
  - `fdt_mem_bank_size()` parses ABL DTB `/memory/reg` and updates `ba->memSize` / `ba->memSizeActual`.
  - On our 8 GB `topaz`: `DTB pa=77D88000 m=EDFE0DD0`, `MEM b=40000000 s=3BB00000`, `DDR base=40000000 size=00000000` (lower 32 bits of `0x1_40000000` + `0x1_00000000` = 4 GiB upper bank).
- **Date & Time / RTC findings:**
  - `Settings → General → Date & Time` hang root cause (`sweetsample=Preferences`): `-[PSGDateTimeController setAutomaticTimeFooter]` → `CoreLocation` (`func_191d969f0`) waiting on `locationd` (no Location Services on `topaz`).
  - `/private/var/db/timezone/localtime -> /usr/share/zoneinfo/Asia/Jakarta` set inside `~/ios-topaz-work/ios16-root-clean.img` (pending `img2simg` + reflash).
  - **`0956-topaz-pmic-rtc-probe.patch`** fixed hunk count (`@@ -22,11 +22,29 @@`, commit `9f742bd`); CI run **`52913610731`** triggered (`xnu/buildtree/` cleaned up).
- **CI runs:**
  - `52913610731` (`queued`/rerun, `macos-15-intel`, commit `9f742bd` — `0956` PMIC RTC probe fix).
  - `52752992429` (`success`, `21m59s`, runner `macos-15-intel`, commit `c66407a` — adds `0955-topaz-boottime-arg.patch` `sweet_boottime=<epoch>`). Tested with `shim/out/shim-boot-0955-wifi.img` (`sweet_boottime=1798682107`); clock updated on boot (displayed `06:24` vs `09:24` WIB due to default iOS timezone, UTC epoch accurate).
  - `52744167531` (`success`, `24m20s`, runner `macos-15-intel`, commit `3de4120` — includes `0953` dynamic FAT16/FAT32 firmware reader for `TopazModem` and `0954` Xcode 16 `iig` compat).
  - `52699684053` (`success`, runner `macos-15-intel`, commit `7520859` — `0952b` diag). Previous base run: `52238040522` (`3d27c42`).
- **🎉 Wi-Fi LIVE (2026-12-30):** Connected to Android Hotspot (WPA2-Personal, 2.4 GHz) using `shim/out/shim-boot-0953-modemb-wifi.img` (`modem=1 wifi=1 modem_part=modem_b`).
  - `spes-fat: FAT16 mounted on modem_b (290 files, cluster 16384 B)`, `MODEM READY`, `wlfw` `cap`/`board data`/`cal_report` all `ok`, `wifid` `HW_SUPPORTED_CHANNELS` answered.
  - Note: `modem_a` had `no valid FAT boot sector` on this device; `modem_b` works cleanly with `0953-topaz-modem-fat-reader.patch`.
- **Docs added:** `docs/` (`1585e25` — `README.md`, `WSL2_BUILD.md`, `BOOT_AND_DEBUG.md`, `CI_AND_PATCHES.md`).
- **Root cause of earlier `seputil[4]` `SIGBUS`:** `dyld_shared_cache_arm64` inside the first `ios16-root.img` (built on NTFS `/mnt/j/` via WSL DrvFs) was corrupted. SHA-256 of extracted `libswiftCoreFoundation.dylib` did not match original `SystemOS.dmg` (`29712b27...` vs `cdf8dec7...`), leaving `__objc_imageinfo` at `0x1d8ed43a0` all zeros (`bit3 = 0`) so `header_info::getHeaderInfoRW()` fell back to `x28 + 0x50` (`__OBJC_RO`, `prot 5/5`) and `str x8, [x0]` faulted. Rebuilding `ios16-root-clean.img` directly on **WSL ext4** fixed it cleanly.
- **Boot test (2026-12-30, `shim-boot-0951.img`, CI run `52664721093`):**
  - Kernel boots on Gold, UFS 3.0 works, HFS+ `ufsroot0` mounts, `launchd` starts and loads `dyld_shared_cache_arm64`.
  - **Blocker:** `seputil[4]` crashes with `SIGBUS` (`namespace 2 subcode 0xa`, `code 0x100000002` `KERN_PROTECTION_FAILURE`) before `main()`.
  - Exact crash (`0951` log): `pc 0x1b5dd81a4` (unslid **`0x1800c41a4`**, `libobjc.A.dylib` `_map_images_nolock + 1068`), `far 0x1b7acaad8` (unslid **`0x181db6ad8`**, `__OBJC_RO`, `prot 5/5` `r-x`).
  - Disassembly of `_map_images_nolock + 1068`: `bl header_info::getHeaderInfoRW()` → `ldr x8, [x0]` (succeeds) → `orr x8, x8, #0x1` → **`str x8, [x0]` (SIGBUS writing to `r-x` `__OBJC_RO`)**.
  - Disassembly of `header_info::getHeaderInfoRW()` (`0x1800c7154`–`0x1800c7214`): when `preoptimized != 1` (at `0x1e1d34361`) or `header_info` flag bit `0x3` is clear (`0x1800c7184`), it falls back to `x0 + 0x50` (inside `__OBJC_RO` `prot 5/5`) instead of the writable `header_info_rw` array in `__OBJC_RW` (via `opt` at `0x1e1d32938`).
  - **Runtime diagnostic (`shim-boot-0952b.img`, CI run `52699684053`, commit `7520859`):**
    - `CRASH seputil objc preopt=1(e0) opt=0x19969ca18(e0) dis=0(e0) x0=0x19b36aad8 x28=0x19b36aa88`
    - Proves `preopt == 1`, `opt != NULL`, `dis == 0`, and `x0 == x28 + 0x50` → the only failing check is `0x1800c7184: tbnz w8, #0x3` (flag bit `0x3` is `0` on that `header_info` in `__OBJC_RO`).
    - Unslid `x28 = 0x181db6a88` (`__OBJC_RO`, `mhdr_off = 0x5711d910`) points to `0x1d8ed43a0` (`/usr/lib/swift/libswiftCoreFoundation.dylib`, `__DATA_CONST.__objc_imageinfo`).
    - Reading `0x1d8ed43a0` in extracted `libswiftCoreFoundation.dylib` gives `ver=0 flags=0x0 bit3=0` (all 8 bytes zero).
  - Unsigned `seputil` exit(0) stub was rejected by `launchd` (`userspace panic: boot task is not a platform binary (data-protection, /usr/libexec/init_data_protection)`). Original `/usr/libexec/seputil` restored in `~/ios-topaz-work/ios16-root.img`.
  - All 42 `dyld_shared_cache_arm64` sub-caches are intact (3.2G); `seputil` is intact (SHA-256 `16fbcd9d...`). `libobjc.A.dylib` kept in WSL at `~/ios-topaz-work/libobjc_out/libobjc.A.dylib`.
  - Commit `6f8e579` ported `shim/loader.c`, `shim/shim.c`, and `0949` lock fix from `KostyagithuJssjsj/ios-topaz`; commit `05c1f4a` added `0951-topaz-seputil-crash-log.patch` (prints `CRASH` before `proc_handle_critical_exit` panic). Note `launchd` itself triggers `userspace panic: boot task failure: data-protection - exited due to SIGBUS` because `seputil` still exits with `SIGBUS`.
- **Local WSL2 note:** Custom kernel `6.18.58.1-microsoft-standard-WSL2+` with `CONFIG_HFSPLUS_FS=y` at `C:\Users\USER\wsl2-bzImage-hfsplus` (configured in `C:\Users\USER\.wslconfig`). `tools/mkiosroot.sh` and `shim/build.sh` converted from CRLF to LF.

### Current status

| Area | State |
| --- | --- |
| Boot | Stock Xiaomi ABL → `fastboot boot` of our shim (boot image v4) → XNU. Boot slots and other OSes on the phone are not touched. |
| CPU | 4× Cortex-A73 ("Gold", MPIDR `0x100`–`0x103`), 16K pages, GICv3, timers. Silver cores (`0x0`–`0x3`) are parked (no 16K granule). |
| Memory | Upper DDR bank `0x1_40000000` + 4 GiB (hard-coded for the 4 GB model; 6 GB model not yet dynamic). |
| Storage | UFS 3.0 at `0x4804000`; journaled HFS+ iOS root in `userdata`, read/write. |
| Userland | Unmodified iPhone X (`iPhone10,3` / `D22AP`) iOS 16.7.16 (20H392) rootfs and shared cache. |
| Display | Kernel IOSurface (`SweetSurface`) + IOMobileFramebuffer (`AppleCLCD`). MDP scans iOS surfaces directly from contiguous RAM below 4 GiB, double-buffered, real cache maintenance. Presented as 1125×2436 canvas centred on 1080×2400 panel. |
| GUI | backboardd, SpringBoard, lock screen, home screen, Settings and other apps. |
| Touch & keys | FocalTech FT5452 on QUP0 SE2 (patch 0087 clock fix; patch 0950 release all contacts on TD_STATUS 0), power and volume keys. |
| Wi-Fi | `TopazModem` (patches 0113–0130): modem PAS boot from `modem_a`, GLINK/QRTR, pd-mapper/tftp/rmtfs, WLFW, copy engines, HTC/WMI/HTT, scan, association, WPA2-PSK 4-way handshake in kernel, Ethernet data path via `wifid`. |
| Battery | Gauge and charger state (patch 0091; charger patch 0148). |
| GPU (in progress) | Adreno 610 via Mesa freedreno behind CoreAnimation's OpenGL ES renderer (patches `0901–0947`, `userland/gpu/`, `userland/mesa/`). Partly derived from HackiOS (see `CREDITS.md`). |
| Device identity | iPhone X (`iPhone10,3` / `D22AP`): no Home button, gesture UI. |

### Known gaps / not working yet

- No Bluetooth, cellular data, camera, sensors, GPS, SEP (`bluetoothd` and `fairplayd.H2` relaunch continuously).
- Frame rate: 25–35 fps in animations (not yet 60).
- Wi-Fi: WPA2-PSK only (no WPA3, open networks untested), no power save, no MAC randomisation.
- Wallpaper and widgets: LaunchServices registers apps but no app extensions on this root (PosterBoard finds no wallpaper provider).
- No real-time clock (date starts at 31 December).
- Only 4 of 8 cores on the 16K-page kernel (4K-page AMP experiment exists in patches `0140–0142`).
- Security is off: permissive AMFI and sandbox, stub AppleKeyStore, no data protection.

## Key hardware facts (topaz / SM6225 "khaje")

- **CPUs:** 4× Kryo 260 Silver (Cortex-A53 class, MIDR `0x51AF8014`, MPIDR `0x0`–`0x3`) + 4× Kryo 260 Gold (Cortex-A73 class, MPIDR `0x100`–`0x103`). Only Gold supports 16K translation granule (`ID_AA64MMFR0.TGran16`). ARMv8.0: no LSE atomics, no RCpc (`ldapr`), no PAN.
- **DDR banks:** `0x40000000`+`0x3bb00000`, `0x80000000`+3 GiB, `0x1_40000000`+4 GiB. All fixed carve-outs are below `0x63900000`.
- **MMIO map:**
  - GICv3: `0xf200000` (redistributors `0xf300000`, stride `0x20000`), virtual timer INTID 19, 19.2 MHz
  - UFS 3.0: `0x4804000`
  - Splash framebuffer: `0x5c000000` (1080×2400 DSI video mode with DSC)
  - `PS_HOLD`: `0x440b000`
  - IMEM restart reason: `0xc12565c`
  - TLMM tiles: WEST `0x500000`, SOUTH `0x900000`, EAST `0xd00000`
- **Touch:** FocalTech FT5452 at `0x38` on QUP0 SE2, raw range 1350×3000 (1.25× panel).
- **Reference:** [MakrSas/topaz-woa](https://github.com/MakrSas/topaz-woa) (`docs/AGENT_BRIEF_drivers.md`).

## How topaz differs from sweet

- **Boot image v4:** Xiaomi topaz ABL ignores boot image v1/v2 and drops the v4 boot ramdisk; the XNU payload is appended to the shim's kernel `Image` after `_end` (`shim/build.sh`, `shim/loader.c`).
- **Gold hand-off:** ABL starts on Silver CPU0 (no 16K granule). The shim wakes Gold CPU `0x100` via PSCI `CPU_ON`, parks Silver in `wfi`, and XNU runs only on Gold (`tools/mkadt.py`, patch 0082).
- **ARMv8.0 builds:** Kernel and `libfirehose_kernel` are built with `-mcpu=cortex-a53`, PAN off, PFZ `casa` replaced with LDAXR/STXR loop (patch 0081, `.github/workflows/xnu.yml`).
- **Userland LSE/LDAPR emulation:** Handled atomically in `handle_uncategorized` (patch 0081).
- **GIC setup:** Shim prepares GICD groups, redistributor wake, and SGIs/PPIs in Group 1 for all Gold cores (`test_gic()` / `gold_gicr_prepare()` in `shim/shim.c`).

## Build workflow

1. **Kernel XNU:**
   - CI: `.github/workflows/xnu.yml` on `macos-14` (Xcode 15; Xcode 16's `iig` does not match xnu-8796 IORPC ABI).
   - Local (Mac): `tools/build-local.sh`.
   - Patches: `xnu/patches/0001–0079` (sweet base), `0080–0152` (topaz port), `0900–0950` (Wi-Fi/GPU/HackiOS/recent fixes).
2. **iOS root image (Linux):**
   - Extract `DeviceTree.d22ap.im4p` from iPhone X 16.7.16 (20H392) IPSW → `research/ipsw-x/d22ap.adt`.
   - `sudo bash tools/mkiosroot.sh OS.dmg SystemOS.dmg AppOS.dmg ios16-root.img 16G`
   - `sudo python3 tools/sweet-root-tweaks.py /mnt/iosroot`
   - `img2simg ios16-root.img ios16-root.simg`
3. **Boot image (Linux):**
   - `python3 tools/mkadt.py shim/out/topaz.adt --highmem`
   - `python3 tools/mkpayload.py xnu/out/kernel.development.sweet shim/out/topaz.adt shim/out/payload.bin --cmdline 'debug=0xc serial=3 cpus=4 keepsyms=1 -noprogress rd=ufsroot0 unentitled_ios_sim_launch=1 ignition_level=1 wdt_test=no_user_checkin ufsrw=1 rootrw=1 launchd_unsecure_cache=1 wdt=-1 sweetfb_noconsole=1 sweetfb_hz=30'`
   - `MKBOOTIMG=/path/to/mkbootimg.py shim/build.sh ../shim/out/payload.bin` → `shim/out/shim-boot.img`
4. **Flash / boot:**
   - Root (destructive to Android `userdata`): `fastboot -S 512M flash userdata ios16-root.simg`
   - Kernel (RAM only): `fastboot boot shim/out/shim-boot.img`

## Important boot-args

- `rd=ufsroot0 ufsrw=1 rootrw=1`: root on `userdata`, writable
- `cpus=4`: all four Gold cores (`cpus=1` fallback)
- `sweetfb_noconsole=1`: stop drawing kernel text over GUI after first frame
- `sweetfb_hz=30`: panel refresh rate of CPU frame copy
- `sweettouch=0`: disable touch driver
- `sweethw=1`: enable sweet's SM7150 key/USB drivers (**unsafe on topaz**)
- `launchd_unsecure_cache=1 wdt=-1 wdt_test=no_user_checkin`: launchd without AMFI; no hardware watchdog

## Recent commits

- `e477291` — `topaz: 0950 touch: release all contacts on TD_STATUS 0 frames`
- `4093a61` — `topaz: 0948 display modes at 60 Hz, 0949 contiguous reserve for screen-sized surfaces`
- `fe7625f` — `GPU, AMP, sound and the rest, now that HackiOS is open source`

## Next / roadmap

- GPU (Adreno 610): render straight into display surfaces, raise GPU clock above 600 MHz with GX voltage vote, then Metal.
- Narrow the GIC fix from the shim and move it into XNU.
- Real-time clock (PMIC RTC or passed by shim).
- Dynamic DDR detection from ABL DTB for 6 GB model support.
- Wi-Fi: WPA3, open networks, power save, MAC randomisation.
- Audio/speaker (`TopazAudio` / ADSP / AudioReach) and wallpaper/widget extensions.
