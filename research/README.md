# JellyfinQt — Phase 0 Research & Architecture Proposal

**Project Name:** `JellyfinQt` (binary: `jellyfinqt`, App ID: `org.jellyfinqt.JellyfinQt`)  
**Target Environment:** Arch Linux + Hyprland (`0.57.2`) + `end-4` / `illogical-impulse`  
**Target Stack:** C++20 · Qt `6.12` (Qt Quick / QML + `org.kde.desktop` + Kirigami) · `libmpv` (`2.6.0` / `mpv 0.42.0`) · CMake (`4.5.1`) · `Qt6::Test`  
**Inspection Date:** 2026-11-29  
**Phase Status:** Phase 0 Complete — Decisions Finalized (ready for Phase 1 approval)

---

## Executive Summary

Your Arch Linux + Hyprland + `end-4` (`illogical-impulse`) desktop already runs a complete, live Material You theming pipeline for Qt 6 applications without requiring a Plasma desktop session. Whenever wallpaper colors update, `matugen` triggers `kde-material-you-colors`, which writes `~/.local/share/color-schemes/MaterialYouDark.colors` and updates `~/.config/kdeglobals` (`widgetStyle=Darkly`, `Theme=breeze-plus-dark`, `Google Sans Flex`, `JetBrainsMono Nerd Font`). Because `QT_QPA_PLATFORMTHEME=kde` is exported in Hyprland's environment, `KDEPlasmaPlatformTheme6.so`, `darkly6.so`, and `qqc2-desktop-style` automatically style Qt Quick applications to match the desktop—including live accent colors, dark/light polarity, icons, and typography.

Designing around this actual environment yields four core architectural decisions:

| Domain | Selected Approach | Why |
| :--- | :--- | :--- |
| **Application & UI** | C++20 + Qt `6.12` (`QApplication`) + Qt Quick / QML + `org.kde.desktop` (`qqc2-desktop-style`) + selective `KF6::Kirigami` | `QApplication` + `org.kde.desktop` inherits `darkly6.so`, `kdeglobals` Material You palettes, `breeze-plus-dark` icons, and `Google Sans Flex` automatically without a custom theme engine or `plasmashell` runtime. |
| **Theme Integration** | Zero hardcoded palettes; bind strictly to `Kirigami.Theme` / `QPalette` | Prevents fighting `kde-material-you-colors` and preserves full compatibility with wallpaper updates and dark/light switching. |
| **Playback Engine** | Abstracted `IPlaybackBackend` with confirmed **direct `libmpv` OpenGL Render API** (`MPV_RENDER_PARAM_WL_DISPLAY` + VA-API + PipeWire + HDR→SDR tone-mapping for v0.1); optional post-MVP external `gpu-next` (`waylandvk`) HDR backend | `libmpv 2.6.0` (`render.h`) only exposes OpenGL/D3D11/SW render targets (no external Vulkan/`gpu-next` target yet), and `--wid` does not exist on Wayland. Direct `libmpv` OpenGL + `WL_DISPLAY` delivers zero-copy RX 7600 VA-API inside QML with clean `mpv` HDR→SDR tone-mapping for v0.1 while keeping post-MVP HDR10 passthrough isolated behind `IPlaybackBackend`. |
| **Jellyfin Client & Testing** | Lean, strongly-typed C++20 client on `Qt6::Network` targeting local `jellyfin-server 12.4-1` (with standard URL/HTTPS support), credentials in `QtKeychain`; **`Qt6::Test` (`QTest`) + `MockJellyfinServer`** | No well-maintained official C++ Qt 6 SDK exists, and WebEngine/CEF clients are excluded. Pure `Qt6::Network` keeps dependencies minimal, avoids `/emby` legacy routes, uses `Authorization: MediaBrowser ...`, and pairs natively with `Qt6::Test` (`QSignalSpy` + Qt event-loop testing) and an in-process mock server. |
| **Linux Integration** | Wayland-native (`wp_fractional_scale_v1`), `zwp_idle_inhibit_manager_v1`, `org.mpris.MediaPlayer2` (`Qt6::DBus`), `org.freedesktop.Notifications`, XDG paths | Integrates cleanly with Hyprland (`0.57.2`), Quickshell media controls, `playerctl`, PipeWire (`1.6.12`), and `xdg-desktop-portal-kde` file dialogs without unnecessary KDE daemon dependencies. |

---

## Deliverable Index

All 11 required Phase 0 deliverables are documented across four focused reports in this directory:

| # | Deliverable | Document & Section |
| :- | :--- | :--- |
| **1** | Desktop environment inspection | [01-environment-and-theme-integration.md](01-environment-and-theme-integration.md#1-desktop-environment-inspection) |
| **2** | Actual `end-4` / Impulse theme integration findings | [01-environment-and-theme-integration.md](01-environment-and-theme-integration.md#2-actual-end-4--impulse-theme-integration-findings) |
| **3** | Qt 6 technology assessment | [02-qt6-and-playback-assessment.md](02-qt6-and-playback-assessment.md#3-qt-6-technology-assessment) |
| **4** | Playback backend comparison | [02-qt6-and-playback-assessment.md](02-qt6-and-playback-assessment.md#4-playback-backend-comparison) |
| **5** | Jellyfin API coverage | [03-jellyfin-api-coverage.md](03-jellyfin-api-coverage.md#5-jellyfin-api-coverage) |
| **6** | Wayland and AMD hardware compatibility assessment | [02-qt6-and-playback-assessment.md](02-qt6-and-playback-assessment.md#6-wayland-and-amd-hardware-compatibility-assessment) |
| **7** | Proposed application architecture | [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md#7-proposed-application-architecture) |
| **8** | Dependency list with justification (+ Arch packaging) | [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md#8-dependency-list-with-justification) |
| **9** | Initial project structure | [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md#9-initial-project-structure) |
| **10** | Phased implementation roadmap (+ Initial vs Postponed scope) | [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md#10-phased-implementation-roadmap--feature-scope) |
| **11** | Known technical risks and unresolved questions | [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md#11-known-technical-risks--unresolved-questions) |

---

## Navigation

1. [01-environment-and-theme-integration.md](01-environment-and-theme-integration.md) — Verified system inventory, Hyprland Lua configuration, Qt 6/KF6 plugins, and the live `matugen` → `kde-material-you-colors` → `kdeglobals` → `Darkly` theming pipeline.
2. [02-qt6-and-playback-assessment.md](02-qt6-and-playback-assessment.md) — Qt Quick Controls vs Kirigami evaluation, `libmpv` vs `MpvQt` vs standalone `gpu-next` vs `dmabuf-wayland`, AMD RX 7600 VA-API decode matrix, and Hyprland Wayland protocol compatibility.
3. [03-jellyfin-api-coverage.md](03-jellyfin-api-coverage.md) — Official Jellyfin REST endpoints, `MediaBrowser` auth & Quick Connect, `DeviceProfile` construction, Direct Play vs Direct Stream vs HLS transcoding, track selection, progress reporting, and mock server testing.
4. [04-architecture-and-roadmap.md](04-architecture-and-roadmap.md) — Layered C++20/QML architecture, component & sequence diagrams, justified dependencies, Arch `PKGBUILD` strategy, initial repository layout, MVP scope, phased roadmap, risks, and open questions.
