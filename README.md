# RuriZygisk (NS-EL2)

**English** | [简体中文](./README_zh-CN.md)

A **Zygisk v4** runtime module tailored for the [**RuriHV**](https://github.com/kongbai141/RuriHV) **ARMv9-A Non-Secure EL2 (`NS-EL2`)** hypervisor framework (forked from NeoZygisk), providing full Zygisk API v4 compatibility without requiring KernelSU, Magisk, APatch, or `/data/adb` root scripts.

---

## Features

1. **Native RuriHV NS-EL2 Integration**:
   - Ships a freestanding ARMv9 BTI-compliant NS-EL2 companion module (`el2/ruri_zygisk.ko`) communicating over `BRK #0x51E0` and `RURIHV_PR_EL2_MOD_CALL`, paired with an embedded Material 3 WebUI (`webroot/index.html`) inside **RuriHV Manager**.
   - Discovers and loads Zygisk modules directly from **RuriHV Manager**'s Direct-Boot Device-Encrypted module store (`/data/user_de/0/io.rurihv.manager/files/modules`) using sealed read-only `memfd` descriptors.
2. **Root-Manager-Free Early Boot**:
   - Loaded automatically at early boot by RuriHV's built-in module loader (`el2/ruri_zygisk.ko` + `sepolicy.rule` + `post-fs-data.sh` / `service.sh`) and protected by RuriHV's **3-Strike Anti-Brick Safe Mode Watchdog**.
3. **Full Zygisk API v4 Compatibility & Trace Cleaning**:
   - Supports standard Zygisk v4 modules (including [**RuriLSPosed**](https://github.com/kongbai141/RuriLSPosed)), companion sockets, PLT hook registration, Bionic linker `solist` scrubbing, and complete post-specialization self-unmapping.

---

## Building

Requirements: JDK 21, Android SDK (`compileSdk 37`) + NDK (`r30` / `30.0.16248370`), and Rust `aarch64-linux-android` toolchain.

```bash
./gradlew :module:zipRelease
```

Output archive:
- `module/build/outputs/release/RuriZygisk-(NS-EL2)-v1.0-*.zip`

---

## Installation

1. Flash a GKI 2.0 kernel (`android17-6.18`) integrated with [**RuriHV**](https://github.com/kongbai141/RuriHV) and install **RuriHV Manager** (`io.rurihv.manager`).
2. In **RuriHV Manager -> Modules**, import `RuriZygisk-(NS-EL2)-v1.0-*.zip` and toggle the module switch **ON**.
3. Reboot the device. Open the **RuriZygisk** WebUI card in **RuriHV Manager** to inspect live NS-EL2 Zygote & fork telemetry.

---

## License

Licensed under the [**GPL-3.0-or-later**](./LICENSE) (NS-EL2 kernel/hypervisor module `el2/ruri_zygisk.c` dual-compatible with **GPL-2.0-only**).
