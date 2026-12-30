# CI Workflow and Local Patches

## GitHub Actions (`.github/workflows/xnu.yml`)

Key changes made on this fork:

1. **Runner:** Switched from retired `macos-14` → `macos-15-intel` → **`macos-15` (arm64)** for better availability and faster builds.
2. **Avoid building `cmake` from source:** Removed `ccache` from `brew install` and set `HOMEBREW_NO_AUTO_UPDATE=1`, `HOMEBREW_NO_INSTALL_UPGRADE=1`, `HOMEBREW_NO_INSTALL_CLEANUP=1`, checking `command -v` before installing each package. On `macos-15-intel`, installing `ccache` triggered a full source build of `cmake 4.5.1` (35–45 minutes wasted).
3. **Xcode 16 `iig` compatibility:** Added `0954-build-xcode16-iig-compat.patch` (from `LatamandoEX/ios-topaz` `0964`) when running on `macos-15`.

## Triggering & Downloading Builds

```powershell
gh workflow run xnu.yml --ref topaz
gh run watch <RUN_ID>
New-Item -ItemType Directory -Force xnu/out-<TAG> | Out-Null
gh run download <RUN_ID> -n xnu-kernel -D xnu/out-<TAG>
```

## Patches & Fixes Added on This Fork

| Commit / Patch | Description |
| --- | --- |
| `6f8e579` | Ported `shim/loader.c` bounds/underflow fixes, `shim/shim.c` D-cache clean before PSCI `CPU_ON`, and `0949` `sweet_surface_lock` fix from `KostyagithuJssjsj/ios-topaz`. |
| `0951-topaz-seputil-crash-log.patch` | Call `sweet_crash_log()` inside `proc_handle_critical_exit()` before panicking and ignore critical exit panic for `seputil`. |
| `0952-topaz-objc-preopt-diag.patch` | Print `libobjc` `preopt`, `opt`, `dis`, `x0`, and `x28` in `sweet_crash_log()` on `seputil` crash. |
| `0953-topaz-modem-fat-reader.patch` | Dynamic read-only FAT16/FAT32 firmware reader for `TopazModem.cpp` (from `LatamandoEX/ios-topaz` `0963`). |
| `0954-build-xcode16-iig-compat.patch` | Xcode 16 `iig` compatibility patch (from `LatamandoEX/ios-topaz` `0964`). |

Patches `0951` and `0952` are diagnostic-only and can be removed once a clean release kernel build is desired.
