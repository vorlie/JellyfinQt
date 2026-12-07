# 2. Qt 6 Technology, Playback Backend & AMD/Wayland Compatibility

This document evaluates the Qt 6 UI stack, compares MPV integration strategies, and verifies Wayland + AMD RX 7600 hardware compatibility against the packages and headers installed on this system.

---

## 3. Qt 6 Technology Assessment

### 3.1 Core Stack: C++20, Qt 6.12, Qt Quick / QML & CMake

- **C++20 + Qt 6.12.1 (`gcc 16.2.1` / `clang 23.1.5`):** Modern Qt 6 aligns well with C++20 (`std::span`, `std::expected`-style result types or clean value DTOs, `std::chrono` strongly typed `JellyfinTicks`, `QProperty` / `Q_PROPERTY` bindings).
- **CMake `4.5.1` + Declarative QML Modules:**
  - `qt_standard_project_setup(REQUIRES 6.8)` + `qt_add_qml_module(...)` compiles QML to C++ via `qmlcachegen`, enforces static checking via `qmllint`, and exposes C++ ViewModels cleanly with `QML_ELEMENT` / `QML_SINGLETON` (eliminating fragile `setContextProperty` magic strings).
  - Enforcing `pragma ComponentBehavior: Bound` across QML files guarantees compile-time property resolution and avoids dynamic scope lookup bugs.
- **Qt Quick vs Qt Widgets:**
  - Qt Quick / QML is the clear choice for a media client: GPU-accelerated scrolling for large poster grids, smooth image crossfades, animated video OSD overlays directly above the video node, and native compatibility with `libmpv` render targets (`QQuickFramebufferObject` / `QSGRenderNode`).

### 3.2 Qt Quick Controls Style Comparison

| Style | Installed Package | Inherits `Darkly` + `MaterialYouDark`? | Icons (`breeze-plus-dark`) | Plasma Runtime Required? | Verdict |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`org.kde.desktop`** (`qqc2-desktop-style`) | `qqc2-desktop-style 6.32.0` | **Yes** — bridges active `QStyle` (`darkly6.so`) + `KColorScheme` (`kdeglobals`) | **Yes** (via `KIconTheme`) | **No** (`QApplication` + KF6 client libs only) | **Selected (Primary)** |
| **`org.kde.breeze`** (`qqc2-breeze-style`) | `qqc2-breeze-style 6.8.3` | Partial (reads `kdeglobals` colors, but hardcodes Breeze geometry instead of `Darkly`) | Yes | No | Fallback only |
| **`Fusion`** | `qt6-declarative 6.12.1` | Reads `QPalette`, ignores `Darkly` widget metrics | Via `QIcon::fromTheme` | No | Clean non-KDE fallback |
| **`Material` / `Universal`** | `qt6-declarative 6.12.1` | **No** — imposes Google Material / Fluent styling & custom palettes | Partial | No | **Rejected** |

**Key Requirement for `org.kde.desktop`:** The application entry point **must** instantiate `QApplication` (from `Qt6::Widgets`) rather than `QGuiApplication`, because `qqc2-desktop-style` delegates control painting and metrics to the active `QStyle` (`darkly6.so`).

### 3.3 Selective KDE Kirigami Usage (Without Runtime Bloat)

`kirigami 6.32.0` and `kirigami-addons 1.16.1` are installed and actively used by `end-4` (`illogical-impulse-quickshell-git` depends on `kirigami`). Using Kirigami **selectively** gives genuine desktop polish while keeping the dependency footprint lean:

- **Use:**
  - `Kirigami.Theme` (`colorSet`, `inherit`, `backgroundColor`, `textColor`, `highlightColor`, `positiveTextColor`, `negativeTextColor`) — automatic live sync with `kdeglobals` / `MaterialYouDark`.
  - `Kirigami.Units` (`smallSpacing`, `mediumSpacing`, `largeSpacing`, `gridUnit`, `shortDuration`, `longDuration`, `iconSizes`) — DPI-aware spacing and animations matching desktop apps.
  - `Kirigami.Icon` — crisp symbolic icon loading and automatic monochrome SVG recoloring from `breeze-plus-dark`.
  - `Kirigami.PlaceholderMessage`, `Kirigami.Action`, `Kirigami.InlineMessage`, `Kirigami.CardsLayout` / `Kirigami.AbstractCard` (or lean custom poster delegates styled with `Kirigami.Theme` tokens).
- **Avoid / Do Not Require:**
  - Do **not** depend on `libplasma`, `KIO` widget dialogs directly (use `QtQuick.Dialogs` which routes through `xdg-desktop-portal` → `org.freedesktop.impl.portal.FileChooser = kde`), `KXmlGui`, `KNotifications` (use standard `org.freedesktop.Notifications` over `Qt6::DBus`), or `KWallet` directly (use `QtKeychain` which supports both `gnome-keyring` and `KWallet` via Secret Service).
  - Avoid forcing mobile-centric `Kirigami.ApplicationWindow` drawer patterns where a clean desktop sidebar + `SplitView` / header toolbar feels more natural on a 1920×1080 Hyprland workspace.

### 3.4 Native Dialogs & Window Integration

- **File / Folder / Message Dialogs:** `QtQuick.Dialogs` automatically uses `KDEPlasmaPlatformTheme6.so` and `xdg-desktop-portal` (`~/.config/xdg-desktop-portal/hyprland-portals.conf` sets `org.freedesktop.impl.portal.FileChooser = kde`), producing native `Darkly`-themed file pickers (e.g., for loading external subtitle files).
- **Client vs Server Window Decorations:** Hyprland (`0.57.2`) tiles windows with 1px borders and `rounding = 18` and negotiates `zxdg_decoration_manager_v1` v2 (`server-side` / borderless tiled). Keeping standard Qt window flags (`Qt::Window`) without custom CSD titlebars integrates cleanly with Hyprland tiling and `dim_inactive`.

---

## 4. Playback Backend Comparison

### 4.1 Verified Local `libmpv` & `MpvQt` Capabilities

Inspection of the installed system headers (`/usr/include/mpv/client.h`, `/usr/include/mpv/render.h`, `/usr/include/mpv/render_gl.h`) and Arch `extra` repositories (`mpv 1:0.42.0-3`, `libmpv 2.6.0`, `libplacebo 7.387.0`, `mpvqt 1.2.1-1`) establishes four hard technical facts:

1. **`libmpv 2.6.0` Render APIs (`render.h`):** Only three render backends exist in `libmpv`: `MPV_RENDER_API_TYPE_OPENGL`, `MPV_RENDER_API_TYPE_D3D11`, and `MPV_RENDER_API_TYPE_SW`. **There is still no upstream caller-owned Vulkan (`gpu-next`) render API** in `libmpv 2.6.0`.
2. **No `--wid` on Wayland (`client.h` line 199):** Passing a window handle via mpv's `wid` option works on X11, Win32, and macOS only. Wayland forbids embedding foreign buffers by window ID.
3. **Mandatory `MPV_RENDER_PARAM_WL_DISPLAY` (`render.h` & `render_gl.h`):** For zero-copy VA-API EGL interop inside an embedded Qt Quick OpenGL render context on Wayland, `MPV_RENDER_PARAM_WL_DISPLAY` **must** pass `QNativeInterface::QWaylandApplication::display()` (`struct wl_display*`) at `mpv_render_context_create()`. Without it, VA-API EGL interop fails or falls back to copy-back (`vaapi-copy`) / software decode.
4. **Mandatory Locale Reset (`client.h` line 147):** `QApplication` initializes locale from the environment, so `std::setlocale(LC_NUMERIC, "C");` **must** be called immediately after constructing `QApplication` and before `mpv_create()`.

### 4.2 Comparison of Playback Architectures

| Criterion | 1. Direct `libmpv` OpenGL Render API *(Recommended Primary)* | 2. `MpvQt` (`mpvqt 1.2.1-1` in Arch `extra`) | 3. Standalone/IPC `mpv` (`--vo=gpu-next --gpu-context=waylandvk`) *(Optional Phase 2+ HDR)* | 4. `vo=dmabuf-wayland` / Custom `wl_subsurface` |
| :--- | :--- | :--- | :--- | :--- |
| **Upstream Maintenance** | `mpv-player/mpv` (`libmpv 2.6.0`) | `invent.kde.org/libraries/mpvqt` (used by Haruna, PlasmaTube; zero KF6 deps) | `mpv-player/mpv` CLI/IPC (`mpv 0.42.0`) | `mpv` Wayland VO (standalone-oriented) |
| **Embedded in QML Scene** | **Yes** (`QQuickFramebufferObject` / `QSGTextureProvider`) | **Yes** (`MpvAbstractItem` + `MpvController`) | **No** (separate Hyprland toplevel window) | Fragile (requires raw `wl_subsurface` + custom OSD) |
| **QML OSD Overlays** | **Native** (Qt Quick items render directly above video node) | **Native** | Separate window / mpv OSC only | Difficult (subsurface z-order & input region juggling) |
| **Qt RHI Backend** | Requires `QSGRendererInterface::OpenGL` | Requires `QSGRendererInterface::OpenGL` | Qt can use Vulkan or OpenGL | N/A |
| **RX 7600 VA-API Zero-Copy** | **Yes** (with `MPV_RENDER_PARAM_WL_DISPLAY` + EGL) | **Yes** (wraps `MPV_RENDER_PARAM_WL_DISPLAY`) | **Yes** (`hwdec=vaapi` + Vulkan/DMABUF) | **Yes** (direct DMABUF scanout) |
| **Wayland Native HDR10 Passthrough** | **No** (tonemaps HDR → SDR via `libmpv` GL shaders/libplacebo) | **No** (same `vo=libmpv` GL constraint) | **Yes** (`--target-colorspace-hint=yes` via `wp_color_manager_v1`) | Partial (no `gpu-next` HDR tone/gamut pipeline) |
| **Testability & Control** | **Highest** — full ownership of render-thread teardown, FBO format, `QOffscreenSurface`, and `IPlaybackBackend` boundary | Good, though couples controller/item model to `MpvAbstractItem` | Good via JSON IPC (`--input-ipc-server`), worse windowed UX | High complexity, poor maintainability |

### 4.3 Recommendation

1. **Define an abstract C++ `IPlaybackBackend` interface** in `core/playback/` so the rest of the application never touches `mpv_handle*` directly.
2. **Implement `MpvBackend` using the direct `libmpv` OpenGL Render API** (`QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)` + `MPV_RENDER_PARAM_WL_DISPLAY` + `hwdec=vaapi` + `ao=pipewire`) as the **MVP primary embedded backend**.
   - Direct `libmpv` (~350–450 LOC) is preferred over `MpvQt` because: (a) we need deterministic control over `QQuickFramebufferObject` / `QSGNode` lifecycle, `MPV_RENDER_PARAM_WL_DISPLAY` error fallback (`vaapi` → `vaapi-copy`), and synchronous `mpv_render_context_free()` on the render thread before `mpv_terminate_destroy()`; and (b) `MpvQt` uses the exact same `MPV_RENDER_API_TYPE_OPENGL` under the hood while imposing its own `MpvController`/`MpvAbstractItem` shape. *(Switching to `MpvQt` remains trivial if preferred, as only `backend/mpv/` changes.)*
3. **Reserve an optional `ExternalMpvHdrBackend`** (Phase 2+) behind `IPlaybackBackend` launching `mpv --vo=gpu-next --gpu-context=waylandvk --target-colorspace-hint=yes --input-ipc-server=...` specifically for users who attach an HDR-calibrated display and want native `wp_color_manager_v1` HDR10 passthrough—while keeping embedded `libmpv` as the seamless everyday player with high-quality `bt.2446a` / `spline` HDR→SDR tone-mapping on the AOC 24G4 (`srgb` preset).

---

## 6. Wayland and AMD Hardware Compatibility Assessment

### 6.1 AMD Radeon RX 7600 (Navi 33) Hardware Video Capabilities

Verified directly via `vainfo` (`libva 2.24.0`, `Mesa Gallium 26.3.1-arch1.3`, `radeonsi`, `navi33`) and `vulkaninfo` (`RADV NAVI33`, Vulkan `1.4.363`):

| Codec | VA-API Profile | Decode (`VLD`) | Encode (`EncSlice`) | Notes for Jellyfin `DeviceProfile` |
| :--- | :--- | :---: | :---: | :--- |
| **H.264 / AVC** | ConstrainedBaseline, Main, High | **Yes** | Yes | Direct Play (`hwdec=vaapi`) |
| **HEVC / H.265** | Main (8-bit), Main10 (10-bit) | **Yes** | Yes | Direct Play (`hwdec=vaapi`, `p010` 10-bit) |
| **VP9** | Profile 0 (8-bit), Profile 2 (10-bit) | **Yes** | No | Direct Play (`hwdec=vaapi`) |
| **AV1** | Profile 0 (8-bit & 10-bit) | **Yes** | Yes | Direct Play (`hwdec=vaapi`) |
| **MPEG-2 / VC-1 / MPEG-4** | — | **No** (no VLD entrypoint) | No | Direct Play via `mpv` FFmpeg CPU decode (trivial on modern Ryzen CPU) |
| **Video Processing** | `VAProfileNone` (`VAEntrypointVideoProc`) | — | — | Supported |

### 6.2 Hyprland `0.57.2` Wayland Protocol Verification

Verified via `wayland-info` on the live session:

| Protocol | Verified Version | Application Impact |
| :--- | :---: | :--- |
| `wp_fractional_scale_manager_v1` + `wp_viewporter` | `v1` | **Automatic in Qt 6.12 (`qt6-wayland`):** UI and `MpvVideoItem` FBO scale cleanly (`devicePixelRatio`) across integer and fractional monitor scales (e.g., `1.25x`, `1.5x`) without XWayland blur. |
| `wp_color_manager_v1` | `v3` | Hyprland supports Wayland color management (`cm = auto`, `hdr: yes`, `bt2020: yes` on `HDMI-A-1`). Qt 6.12 / external `gpu-next` (`waylandvk`) can leverage it for HDR; embedded `libmpv` OpenGL renders in SDR `sRGB` unless extended surface formats are negotiated. |
| `zwp_linux_dmabuf_v1` | `v5` | Enables zero-copy DMA-BUF texture import between Mesa VA-API (`radeonsi`) and EGL/OpenGL (`libmpv` + Qt Quick). |
| `zwp_idle_inhibit_manager_v1` | `v1` | **Supported natively by Hyprland** (verified alongside `hypridle 0.1.8`). Creating a `zwp_idle_inhibitor_v1` on the active playback `wl_surface` prevents screen blanking/locking during video playback without hacks. |
| `zxdg_decoration_manager_v1` | `v2` | Hyprland negotiates server-side window borders cleanly; no custom client titlebar needed. |
| `wp_content_type_manager_v1` | `v1` | Allows hinting `video` content type on the surface during playback. |
| `wp_presentation` / `wp_fifo_manager_v1` / `wp_commit_timing_manager_v1` | `v2` / `v1` / `v1` | Modern frame pacing protocols exposed by Hyprland `0.57.2` (`HDMI-A-1` runs at `180Hz`, giving clean frame-time multiples for 24/30/60fps video). |
| `wp_tearing_control_manager_v1` | `v1` | Available, though normal VSync presentation via Qt Quick render loop is preferred for tear-free video. |

### 6.3 Linux Desktop Integration Details

- **Fullscreen & Multi-Monitor:**
  - Use `QWindow::showFullScreen()` (`xdg_toplevel.set_fullscreen`). Because `~/.config/hypr/hyprland/rules.lua` includes `suppress_event = "maximize"`, **never** implement a "maximize-to-play" shortcut; toggle Hyprland fullscreen or an in-window theater mode instead.
  - Because `monitors.lua` can add secondary monitors with differing scales/refresh rates, size the `libmpv` FBO using `width() * window()->devicePixelRatio()` and watch `QWindow::screenChanged` to refresh display scale/colorimetry hints.
- **MPRIS2 (`org.mpris.MediaPlayer2` over `Qt6::DBus`):**
  - Exposes `org.mpris.MediaPlayer2` and `org.mpris.MediaPlayer2.Player` (`Play`, `Pause`, `PlayPause`, `Stop`, `Seek`, `SetPosition`, `Metadata` with cached artwork `file://` URL).
  - Verified `playerctl 2.4.1` and Quickshell's `mediaControls` layer are running on this desktop, so MPRIS2 immediately integrates playback controls into your `end-4` top bar / media widget and Hyprland media keybinds.
- **PipeWire Audio (`pipewire 1.6.12`):**
  - `mpv` natively lists `pipewire` as its primary `ao` (`mpv --ao=help`). Setting `ao=pipewire`, `audio-client-name=<AppName>`, and `pipewire-buffer=native` ensures clean stream metadata in WirePlumber / Quickshell audio mixer (`Arctis Nova 3X Wireless`, `Navi 31 HDMI/DP Audio`).
- **Notifications & XDG Directories:**
  - Desktop notifications via `org.freedesktop.Notifications` over `Qt6::DBus` (delivered cleanly to Quickshell's `notificationPopup` daemon).
  - Strictly follow XDG Base Directory paths via `QStandardPaths`:
    - Config: `~/.config/<app>/` (`QStandardPaths::AppConfigLocation`)
    - Cache (artwork + SQLite metadata): `~/.cache/<app>/` (`QStandardPaths::CacheLocation`)
    - State (window geometry, logs): `~/.local/state/<app>/` (`QStandardPaths::StateLocation` / `GenericStateLocation`)
    - Secrets (Jellyfin access tokens): System Secret Service via `QtKeychain` (`gnome-keyring 51.1` / `kwallet 6.32` are both installed; `illogical-impulse-kde` includes `gnome-keyring`).

---

## Upstream Documentation & Source Links

- Qt 6 Documentation (`QQuickFramebufferObject`, `QWaylandApplication`, `Qt Quick`): <https://doc.qt.io/qt-6/>
- KDE Kirigami: <https://develop.kde.org/frameworks/kirigami/>
- `qqc2-desktop-style`: <https://invent.kde.org/frameworks/qqc2-desktop-style>
- `MpvQt`: <https://invent.kde.org/libraries/mpvqt>
- `mpv` & `libmpv` Reference (`client.h`, `render.h`, `render_gl.h`): <https://mpv.io/manual/stable/> and <https://github.com/mpv-player/mpv>
- Hyprland Documentation & Protocols: <https://wiki.hypr.land/> and <https://github.com/hyprwm/Hyprland>
- Wayland Protocols Explorer: <https://wayland.app/protocols/>
- MPRIS D-Bus Interface Specification: <https://specifications.freedesktop.org/mpris-spec/latest/>
