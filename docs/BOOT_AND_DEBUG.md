# Booting, Flashing, and Debugging on topaz

## Flashing `userdata` (Destructive to Android User Data)

On Windows, `fastboot.exe` can fail with `error: output_file_init: malloc zero_buf: Not enough space` when using `-S 512M`. Use **`-S 128M`** instead:

```powershell
fastboot -S 128M flash userdata \\wsl$\Ubuntu\home\anindito\ios-topaz-work\ios16-root-clean.simg
```

Boot the kernel from RAM (boot slots and recovery are never modified):

```powershell
fastboot boot E:\ionic\ios-topaz\shim\out\shim-boot-0952b.img
```

If `fastboot boot` stalls at `Sending` right after a large flash, hold **Power + Volume Down** to re-enter fastboot and run `fastboot boot` again.

## Useful Boot-Args

| Boot-arg | Purpose |
| --- | --- |
| `rd=ufsroot0 ufsrw=1 rootrw=1` | Mount iOS HFS+ root from `userdata` read/write |
| `cpus=4` | Enable all four Gold Cortex-A73 cores (`cpus=1` fallback) |
| `sweetfb_noconsole=1` | Hide kernel console text after the first iOS frame (omit for live console debugging) |
| `sweetfb_hz=30` | Panel refresh rate for the CPU frame copy |
| `sweetlog=modem,wlfw,wlan,wifi,en0,wifid` | Filter on-screen console output to lines matching those substrings (patch `0112`) |
| `modem=1 wifi=1` | Opt-in to `TopazModem` and `wifid` / `en0` Wi-Fi bring-up (patches `0113` & `0123`) |
| `modem_part=modem_b` | Load modem firmware from slot B instead of default `modem_a` |

## Milestone Result (2026-12-30)

- Booted **iOS 16.7.16 (`20H392`)** to **Settings → General → About** on Redmi Note 12 4G (`topaz`):
  - Name: `iPhone`
  - iOS Version: `16.7.16`
  - Model Name: `iPhone X`
  - Capacity / Available: `17 GB` / `4 GB`
- Touch, power/volume keys, Airplane Mode toggle, and GUI navigation work.

## Debugging Case Study: `seputil[4]` `SIGBUS`

When the initial `ios16-root.img` was built on NTFS `/mnt/j/`, booting failed with:

```text
panic(...): seputil[4] exited -- exit reason namespace 2 subcode 0xa
```

1. **Patch `0951`** logged the crash before `proc_handle_critical_exit()` panicked:
   - `pc = 0x1800c41a4` (`libobjc.A.dylib` `_map_images_nolock + 1068`)
   - `far = 0x181db6ad8` (`__OBJC_RO`, `prot 5/5`)
   - Disassembly: `bl header_info::getHeaderInfoRW()` → `ldr x8, [x0]` → `orr x8, x8, #1` → `str x8, [x0]` (`SIGBUS`).
2. **Patch `0952`** dumped runtime state:
   - `preopt=1 opt=0x19969ca18 dis=0 x0=0x19b36aad8 x28=0x19b36aa88` (`x0 == x28 + 0x50`).
3. Following `[x28 + 0x8]` identified `/usr/lib/swift/libswiftCoreFoundation.dylib` (`0x1d8ed43a0`, `__DATA_CONST.__objc_imageinfo`), which had `ver=0 flags=0x0 bit3=0`.
4. SHA-256 comparison against `SystemOS.dmg` proved corruption (`29712b27...` vs `cdf8dec7...`). Rebuilding on WSL ext4 produced a byte-identical `libswiftCoreFoundation.dylib` and booted iOS cleanly.

## Debugging Wi-Fi (`TopazModem`)

Wi-Fi is opt-in via `modem=1 wifi=1`. On our device:
- `modem_a`: `modem.mdt: crc32 7511eaf4, expected 8742d22b` → `bad ELF header`.
- `modem_b`: loaded `modem.mdt` and `modem.b01–b18`, but with mismatched CRCs (`modem.b18: 2959785 of 2959881 bytes`).
- Fix: **patch `0953`** adds a dynamic read-only FAT16/FAT32 firmware reader to `TopazModem.cpp` (from `LatamandoEX/ios-topaz` `0963`) so firmware loads from any MIUI/HyperOS `modem_a`/`modem_b` build without hardcoded offsets.
