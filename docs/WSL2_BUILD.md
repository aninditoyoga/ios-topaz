# Building ios-topaz on Windows + WSL2

This guide captures the exact working build setup verified on Windows with WSL2 Ubuntu.

## 1. Custom WSL2 Kernel with `HFSPLUS_FS`

The stock Microsoft WSL2 kernel does not include `CONFIG_HFSPLUS_FS`, so `mount -t hfsplus` fails with `unknown filesystem type 'hfsplus'`.

```bash
sudo apt-get update
sudo apt-get install -y flex bison libssl-dev libelf-dev bc dwarves pahole build-essential git curl cpio rsync

mkdir -p ~/wsl2-kernel && cd ~/wsl2-kernel
git clone --depth 1 --branch linux-msft-wsl-6.18.58.1 https://github.com/microsoft/WSL2-Linux-Kernel.git src
cd src
cp Microsoft/config-wsl .config
scripts/config --enable HFSPLUS_FS
yes '' | make oldconfig >/dev/null
make -j$(nproc) bzImage
cp arch/x86/boot/bzImage /mnt/c/Users/USER/wsl2-bzImage-hfsplus
```

Configure `C:\Users\USER\.wslconfig`:

```ini
[wsl2]
kernel=C:\\Users\\USER\\wsl2-bzImage-hfsplus
```

Restart WSL2 (`wsl --shutdown`) and verify:

```bash
uname -r
grep hfs /proc/filesystems   # should list: hfsplus
```

## 2. Extract IPSW Assets

From `iPhone10,3,iPhone10,6_16.7.16_20H392_Restore.ipsw`:

- `Firmware/all_flash/DeviceTree.d22ap.im4p` → extract LZFSE payload to `research/ipsw-x/d22ap.adt` via:
  ```bash
  ipsw img4 im4p extract research/ipsw-x/DeviceTree.d22ap.im4p -o research/ipsw-x/d22ap.adt
  ```
- `BuildManifest.plist` (`d22ap` Erase identity):
  - `OS`: `087-86698-044.dmg`
  - `Cryptex1,SystemOS`: `087-86593-047.dmg`
  - `Cryptex1,AppOS`: `087-86715-047.dmg`

Extract those three DMGs into `~/ios-topaz-work/ipsw/` and symlink them as `OS.dmg`, `SystemOS.dmg`, and `AppOS.dmg`.

## 3. Build `apfs-fuse` (CMake 4.x)

```bash
sudo apt install -y build-essential cmake git libfuse3-dev zlib1g-dev libbz2-dev libattr1-dev rsync android-sdk-libsparse-utils
git clone --recursive https://github.com/sgan81/apfs-fuse.git ~/apfs-fuse
cmake -S ~/apfs-fuse -B ~/apfs-fuse/build -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build ~/apfs-fuse/build -j$(nproc)
sudo install -m 0755 ~/apfs-fuse/build/apfs-fuse /usr/local/bin/apfs-fuse
```

## 4. Build the iOS Root Image on WSL ext4

> **Important:** Always build `ios16-root.img` on **WSL ext4** (`~/ios-topaz-work/`), **never** on an NTFS/DrvFs mount such as `/mnt/j/`. Writing a 16 GB loop-mounted HFS+ volume over DrvFs is much slower and can silently corrupt `dyld_shared_cache_arm64` (we observed `libswiftCoreFoundation.dylib` SHA-256 mismatch and `seputil[4]` `SIGBUS` until rebuilding on ext4).

Ensure `tools/mkiosroot.sh` and `shim/build.sh` use **LF** line endings (`\n`), then run:

```bash
sudo bash /mnt/e/ionic/ios-topaz/tools/mkiosroot.sh \
  ~/ios-topaz-work/ipsw/OS.dmg \
  ~/ios-topaz-work/ipsw/SystemOS.dmg \
  ~/ios-topaz-work/ipsw/AppOS.dmg \
  ~/ios-topaz-work/ios16-root-clean.img 16G

sudo fsck.hfsplus -fy ~/ios-topaz-work/ios16-root-clean.img || true
sudo mkdir -p /mnt/iosroot
sudo mount -t hfsplus -o loop,force ~/ios-topaz-work/ios16-root-clean.img /mnt/iosroot
sudo python3 /mnt/e/ionic/ios-topaz/tools/sweet-root-tweaks.py /mnt/iosroot
sudo umount /mnt/iosroot

img2simg ~/ios-topaz-work/ios16-root-clean.img ~/ios-topaz-work/ios16-root-clean.simg
```

Note: `Volume header needs minor repair` on the read-only `fsck.hfsplus -f -n` pass is harmless on Linux `hfsplus`. Errors such as `Invalid key length` or `Catalog file entry not found for extent` indicate corruption — rebuild on ext4.

## 5. Pack ADT, Payload, and `shim-boot.img`

```powershell
python tools/mkadt.py shim/out/topaz.adt --highmem
python tools/mkpayload.py xnu/out/kernel.development.sweet shim/out/topaz.adt shim/out/payload.bin `
  --cmdline 'debug=0xc serial=3 cpus=4 keepsyms=1 -noprogress rd=ufsroot0 unentitled_ios_sim_launch=1 ignition_level=1 wdt_test=no_user_checkin ufsrw=1 rootrw=1 launchd_unsecure_cache=1 wdt=-1 sweetfb_noconsole=1 sweetfb_hz=30'
```

In WSL (after cloning AOSP `mkbootimg` to `~/mkbootimg_src`):

```bash
git clone --depth 1 https://android.googlesource.com/platform/system/tools/mkbootimg ~/mkbootimg_src
MKBOOTIMG="python3 $HOME/mkbootimg_src/mkbootimg.py" bash /mnt/e/ionic/ios-topaz/shim/build.sh /mnt/e/ionic/ios-topaz/shim/out/payload.bin
```
