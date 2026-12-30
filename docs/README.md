# ios-topaz Documentation

Technical guides and bring-up notes for running **iOS 16.7.16 (`20H392`, iPhone X userland)** on **Xiaomi Redmi Note 12 4G (`topaz` / `tapas`, SM6225 "khaje")**.

## Guides

- [WSL2_BUILD.md](WSL2_BUILD.md) — Custom WSL2 kernel with `HFSPLUS_FS`, `apfs-fuse`, clean `ios16-root-clean.img` build on ext4, and `shim-boot.img` packing.
- [BOOT_AND_DEBUG.md](BOOT_AND_DEBUG.md) — Fastboot flashing (`-S 128M`), safe RAM booting, `sweetlog` filtering, Wi-Fi boot-args, and the `seputil` / `dyld_shared_cache` case study.
- [CI_AND_PATCHES.md](CI_AND_PATCHES.md) — GitHub Actions XNU build setup (`macos-15` arm64 / Xcode 16 `iig`), Homebrew `ccache`/`cmake` notes, and custom patches `0951–0954`.

See also:
- [../README.md](../README.md) — Project overview, hardware facts, and upstream patch table.
- [../NOTES.md](../NOTES.md) — Active agent handoff and milestone log.
