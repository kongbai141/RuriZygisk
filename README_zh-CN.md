# RuriZygisk (NS-EL2)

[English](./README.md) | **简体中文**

专为 [**RuriHV**](https://github.com/kongbai141/RuriHV) **ARMv9-A 非安全态 EL2（`NS-EL2`）** 虚拟机框架适配的 **Zygisk v4** 运行时模块（基于 NeoZygisk 分支改造），无需安装 KernelSU、Magisk、APatch 或任何 `/data/adb` Root 引导脚本即可提供完整 Zygisk API v4 兼容。

---

## 核心特性

1. **原生接入 RuriHV NS-EL2 框架**：
   - 内置符合 ARMv9 `BTI` 与 `W^X` 规范的 NS-EL2 虚拟机模块（`el2/ruri_zygisk.ko`，支持 `BRK #0x51E0` 与 `RURIHV_PR_EL2_MOD_CALL` 状态遥测），并提供 **RuriHV Manager** 内嵌 WebUI 面板（`webroot/index.html`）。
   - 直接从 **RuriHV Manager** 的 Direct-Boot 设备加密目录（`/data/user_de/0/io.rurihv.manager/files/modules`）扫描并通过只读密封 `memfd` 加载下游 Zygisk 模块。
2. **无 Root 管理器早期启动与防砖保护**：
   - 由 RuriHV 内置早期模块加载器在 `boot` 阶段自动完成 `el2/ruri_zygisk.ko`、`sepolicy.rule` 与 `post-fs-data.sh` / `service.sh` 引导，并受 RuriHV **连续 3 次启动失败自动禁用模块（Safe Mode）** 保护。
3. **完整 Zygisk API v4 兼容与痕迹清理**：
   - 完整兼容标准 Zygisk v4 模块（包括 [**RuriLSPosed**](https://github.com/kongbai141/RuriLSPosed)）、Companion Socket、PLT Hook、Bionic `solist` 计数还原及应用孵化后自卸载清理。

---

## 编译构建

环境要求：JDK 21、Android SDK（`compileSdk 37`）+ NDK（`30.0.16248370`）及 Rust `aarch64-linux-android` 目标工具链。

```bash
./gradlew :module:zipRelease
```

构建产物：
- `module/build/outputs/release/RuriZygisk-(NS-EL2)-v1.0-*.zip`

---

## 安装方式

1. 刷入已集成 [**RuriHV**](https://github.com/kongbai141/RuriHV) 的 GKI 2.0 内核（`android17-6.18`）并安装 **RuriHV Manager**（`io.rurihv.manager`）。
2. 在 **RuriHV Manager -> 模块** 页面导入 `RuriZygisk-(NS-EL2)-v1.0-*.zip` 并打开开关。
3. 重启设备后即可生效，可在 **RuriHV Manager** 中点开模块 WebUI 查看 NS-EL2 实时孵化状态。

---

## 许可证

本项目遵循 [**GPL-3.0-or-later**](./LICENSE) 开源协议（其中 `el2/ruri_zygisk.c` 遵循 **GPL-2.0-only**）。
