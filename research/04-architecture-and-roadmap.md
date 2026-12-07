# 4. Proposed Application Architecture, Dependencies, Structure & Roadmap

This document defines the modular C++20 / Qt 6 architecture, justified dependency list, Arch Linux packaging strategy, initial project layout, MVP scope, phased implementation roadmap, and technical risks.

---

## 7. Proposed Application Architecture

### 7.1 Layered Component Architecture

The codebase separates **Core Domain & Protocol Logic** (`core/`), **Playback & Desktop Adapters** (`backend/`, `platform/`), **Presentation ViewModels** (`ui/models/`), **Declarative QML Views** (`ui/qml/`), and the **Application Shell** (`app/`). Nothing inside `core/` depends on QML, `QtQuick`, `libmpv`, or DBus concrete implementations; tests exercise `core/` directly against `MockJellyfinServer` and `MockPlaybackBackend`.

```mermaid
flowchart TB
    subgraph Shell["Application Shell (src/app/)"]
        MAIN["main.cpp<br/>QApplication, setlocale(C),<br/>QQuickWindow::setGraphicsApi(OpenGL), DI"]
    end

    subgraph Presentation["QML Presentation Layer (src/ui/qml/)"]
        VIEWS["MainWindow, HomePage, LibraryPage,<br/>DetailPage, SearchPage, PlayerPage, SettingsPage"]
    end

    subgraph ViewModels["ViewModels & Models (src/ui/models/)"]
        VM["AppViewModel, HomeModel, LibraryModel<br/>(QAbstractListModel), DetailViewModel, PlayerViewModel"]
        IMG["ArtworkImageProvider<br/>(QQuickAsyncImageProvider)"]
    end

    subgraph Core["Application Core (src/core/) — UI-Independent"]
        SESSION["SessionManager &amp; AuthStateMachine"]
        JFIN["JellyfinClient + DiscoveryClient<br/>(Qt6::Network, DTOs, DeviceProfile)"]
        CACHE["MetadataCache (SQLite) &amp; ImageCache (LRU)"]
        PCTRL["PlaybackController<br/>(Resume, Progress Timer, Track Mapping)"]
        CFG["AppConfig (QStandardPaths XDG)"]
        IFACES["Interfaces:<br/>IPlaybackBackend, ICredentialStore,<br/>IIdleInhibitor, IMprisService"]
    end

    subgraph Adapters["Concrete Adapters (src/backend/ &amp; src/platform/)"]
        MPV["MpvBackend + MpvVideoItem<br/>(libmpv GL + WL_DISPLAY + VA-API + PipeWire)"]
        KC["QtKeychainStore<br/>(qtkeychain-qt6)"]
        LINUX["Linux Integration (Qt6::DBus + Wayland)<br/>MprisService, WaylandIdleInhibitor, NotificationService"]
    end

    MAIN --> VIEWS
    MAIN --> VM
    MAIN --> CORE_INIT["Wires Core + Adapters"]
    VIEWS --> VM
    VIEWS --> IMG
    VIEWS --> MPV
    VM --> SESSION
    VM --> JFIN
    VM --> CACHE
    VM --> PCTRL
    VM --> CFG
    IMG --> CACHE
    IMG --> JFIN
    SESSION --> JFIN
    SESSION --> IFACES
    PCTRL --> JFIN
    PCTRL --> IFACES
    MPV -.implements.-> IFACES
    KC -.implements.-> IFACES
    LINUX -.implements.-> IFACES
```

### 7.2 Responsibility Boundaries

| Module | Directory | Responsibilities | Strict Exclusions |
| :--- | :--- | :--- | :--- |
| **Application Shell** | `src/app/` | `QApplication` bootstrap, `std::setlocale(LC_NUMERIC, "C")`, `QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL)`, dependency wiring, graceful shutdown. | Business logic, raw HTTP calls, QML layout code. |
| **QML Presentation** | `src/ui/qml/` | Declarative views (`Kirigami` + `QtQuick.Controls`), keyboard shortcuts, responsive grids, video OSD overlay. | Direct network calls, `libmpv` commands, hardcoded colors/fonts. |
| **ViewModels & Models** | `src/ui/models/` | `QAbstractListModel` with incremental `fetchMore()` pagination, `QQuickAsyncImageProvider` for artwork, debounced search. | Raw JSON parsing or SQL queries. |
| **Jellyfin API Client** | `src/core/jellyfin/` | Typed REST client (`Qt6::Network`), UDP `7359` discovery, `Authorization: MediaBrowser ...` header builder, `DeviceProfile` builder, DTO structs. | UI state, keyring access, `libmpv` calls. |
| **Session & Auth** | `src/core/session/` | Server selection, password & Quick Connect auth state machine, token restore/logout via `ICredentialStore`. | Hardcoded secrets or plaintext token files. |
| **Caching** | `src/core/cache/` | Bounded disk/memory LRU artwork cache keyed by `(serverId, itemId, imageType, tag, maxWidth)`; SQLite metadata cache for fast startup & offline metadata display. | Blocking UI thread on disk/DB I/O. |
| **Playback Controller** | `src/core/playback/` | Mediates `PlaybackInfo` → Direct Play / Direct Stream / HLS Transcode → `IPlaybackBackend`, tracks `PlaySessionId`, emits `Playing` / `Progress` (10s) / `Stopped`, manages `ActiveEncodings` cleanup & MPRIS/Idle inhibit hooks. | OpenGL / Wayland / FBO details. |
| **MPV Backend** | `src/backend/mpv/` | Implements `IPlaybackBackend` via `libmpv` (`render_gl.h`, `MPV_RENDER_PARAM_WL_DISPLAY`, `hwdec=vaapi`, `ao=pipewire`) + `MpvVideoItem` (`QQuickFramebufferObject`). | Jellyfin HTTP API or session logic. |
| **Config & Persistence** | `src/core/config/` | Typed settings (max streaming bitrate, subtitle/audio language prefs, preferred `hwdec`, cache limits) persisted in XDG config (`QStandardPaths`). | Secrets/tokens. |
| **Linux Integration** | `src/platform/linux/` | `MprisService` (`org.mpris.MediaPlayer2`), `WaylandIdleInhibitor` (`zwp_idle_inhibit_manager_v1`), `NotificationService` (`org.freedesktop.Notifications`). | Core playback state ownership. |

### 7.3 End-to-End Playback Lifecycle Sequence

```mermaid
sequenceDiagram
    actor User
    participant QML as DetailPage / PlayerPage (QML)
    participant PC as PlaybackController
    participant JF as JellyfinClient
    participant MPV as MpvBackend (libmpv)
    participant LIN as WaylandIdleInhibitor &amp; MPRIS2

    User->>QML: Click "Play" / "Resume"
    QML->>PC: playItem(itemId, resumeTicks)
    PC->>JF: POST /Items/{id}/PlaybackInfo (DeviceProfile)
    JF-->>PC: MediaSources + PlaySessionId + DirectPlay/Transcode URL
    PC->>MPV: loadMedia(url, headers, startSeconds, tracks)
    MPV-->>PC: playbackStarted(duration, tracks)
    PC->>JF: POST /Sessions/Playing
    PC->>LIN: acquireIdleInhibit() + updateMprisMetadata()
    loop Every 10s (or on Pause/Seek)
        MPV-->>PC: positionChanged(pos)
        PC->>JF: POST /Sessions/Playing/Progress
        PC->>LIN: updateMprisPosition(pos)
    end
    User->>QML: Stop / Close Player
    QML->>PC: stop()
    PC->>MPV: stop()
    PC->>JF: POST /Sessions/Playing/Stopped (finalPositionTicks)
    opt If Server Transcoding
        PC->>JF: DELETE /Videos/ActiveEncodings
    end
    PC->>LIN: releaseIdleInhibit() + setMprisStopped()
```

---

## 8. Dependency List with Justification

### 8.1 Build & Direct Link Dependencies

| Dependency | Arch Package (Verified Installed) | License | Justification |
| :--- | :--- | :--- | :--- |
| **C++20 Compiler & Build** | `gcc 16.2.1` / `clang 23.1.5`, `cmake 4.5.1`, `ninja 1.13.2`, `extra-cmake-modules 6.32.0` | GPL / BSD | Standard modern Qt 6 + KF6 CMake build pipeline. |
| **Qt 6 Core, Gui, Widgets** | `qt6-base 6.12.1` | LGPL-3.0 | Event loop, `QApplication` (mandatory for `qqc2-desktop-style` / `Darkly`), `QStandardPaths`, `QSettings`. |
| **Qt 6 Quick & Controls2** | `qt6-declarative 6.12.1` | LGPL-3.0 | GPU-accelerated QML UI, `QQuickFramebufferObject`, `qt_add_qml_module`, `QQuickAsyncImageProvider`. |
| **Qt 6 Network & WebSockets** | `qt6-base`, `qt6-websockets 6.12.1` | LGPL-3.0 | Jellyfin REST client, UDP `7359` discovery, TLS pinning, WebSocket session channel. |
| **Qt 6 DBus, Sql, Svg, WaylandClient** | `qt6-base`, `qt6-svg`, `qt6-wayland 6.12.1` | LGPL-3.0 | MPRIS2 & Notifications D-Bus, SQLite metadata cache, SVG icon/logo rendering, `QWaylandApplication::display()` native interface. |
| **Qt 6 ImageFormats (+ AVIF)** | `qt6-imageformats 6.12.1`, `qt6-avif-image-plugin 0.10.1` | LGPL-3.0 | WebP/AVIF/JPEG/PNG poster & backdrop decoding from Jellyfin. |
| **KF6 Kirigami, ColorScheme, IconThemes** | `kirigami 6.32.0`, `kcolorscheme 6.32.0`, `kiconthemes 6.32.0` | LGPL-2.0+ | `Kirigami.Theme` / `Units` / `Icon` / `PlaceholderMessage`, live `kdeglobals` Material You colors, `breeze-plus-dark` icon loading—zero Plasma daemon dependencies. |
| **`libmpv` (`mpv`)** | `mpv 1:0.42.0-3` (`libmpv 2.6.0`) | GPL-2.0+ / LGPL-2.1+ | Embedded hardware-accelerated playback (VA-API + `libass` + PipeWire + FFmpeg). |
| **`QtKeychain` (Qt 6)** | `qtkeychain-qt6 0.18.0-1` | Modified BSD | Secure storage of Jellyfin access tokens in Secret Service (`gnome-keyring` / `KWallet`). |
| **`wayland-client` & `wayland-protocols`** | `wayland`, `wayland-protocols 1.50-1` | MIT | Generating C++ bindings (`wayland-scanner`) for `zwp_idle_inhibit_manager_v1` (`idle-inhibit-unstable-v1.xml`). |

### 8.2 Runtime Theme & Media Environment Packages (Non-Linked)

- `qqc2-desktop-style 6.32.0` + `plasma-integration 6.8.3` + `darkly-bin 0.5.47` + `breeze-plus 6.28.0`: Already installed via `end-4` / `illogical-impulse`; provide automatic `Darkly` + `MaterialYouDark` styling at runtime (application degrades gracefully to `Fusion` if absent).
- `mesa 26.3.1` (`radeonsi`), `libva 2.24.1`, `pipewire 1.6.12`: Provide VA-API decode and native audio routing.

### 8.3 Test-Only Dependencies

- **`Qt6::Test` (`QTest`)** *(Selected)*: Ships directly inside `qt6-base` (zero extra dependency) and provides native `QSignalSpy`, Qt event-loop integration (`QTRY_COMPARE`, `QSignalSpy::wait`), and `QTEST_GUILESS_MAIN`—ideal for testing async `QNetworkAccessManager` calls, `PlaybackController` state transitions, `DeviceProfile` generation, and the `QTcpServer`-based `MockJellyfinServer`.

### 8.4 Arch Linux Packaging Strategy

- **Install Layout:** Use standard `GNUInstallDirs` (`CMAKE_INSTALL_PREFIX=/usr`), installing:
  - Binary: `/usr/bin/jellyfinqt`
  - Desktop Entry: `/usr/share/applications/org.jellyfinqt.JellyfinQt.desktop` (with `Categories=AudioVideo;Video;Player;Qt;`)
  - AppStream Metadata: `/usr/share/metainfo/org.jellyfinqt.JellyfinQt.metainfo.xml`
  - Icon: `/usr/share/icons/hicolor/scalable/apps/org.jellyfinqt.JellyfinQt.svg`
- **`PKGBUILD` Strategy:** Maintain `packaging/arch/PKGBUILD` in-repo using `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX=/usr`, running `ctest --test-dir build --output-on-failure` inside `check()`, and declaring explicit runtime `depends` (`qt6-base`, `qt6-declarative`, `qt6-wayland`, `qt6-svg`, `qt6-websockets`, `qt6-imageformats`, `kirigami`, `kcolorscheme`, `kiconthemes`, `mpv`, `qtkeychain-qt6`, `wayland`) plus `optdepends` (`qqc2-desktop-style`, `plasma-integration`, `qt6-avif-image-plugin`).

---

## 9. Initial Project Structure

```text
JellyfinQt/
├── CMakeLists.txt                     # C++20, Qt 6.8+, KF6, libmpv, CTest setup
├── CMakePresets.json                  # Debug / RelWithDebInfo / ASan-UBSan presets
├── research/                          # Phase 0 research & architecture documents
├── packaging/
│   └── arch/
│       └── PKGBUILD                   # Arch Linux native package recipe
├── data/
│   ├── org.jellyfinqt.JellyfinQt.desktop
│   ├── org.jellyfinqt.JellyfinQt.metainfo.xml
│   └── icons/
│       └── org.jellyfinqt.JellyfinQt.svg
├── src/
│   ├── app/
│   │   ├── CMakeLists.txt
│   │   └── main.cpp                   # QApplication, LC_NUMERIC=C, OpenGL RHI, DI
│   ├── core/
│   │   ├── CMakeLists.txt             # Pure QtCore/Network/Sql static library (testable)
│   │   ├── config/
│   │   │   ├── AppConfig.hpp/.cpp
│   │   ├── cache/
│   │   │   ├── ImageCache.hpp/.cpp
│   │   │   └── MetadataCache.hpp/.cpp
│   │   ├── jellyfin/
│   │   │   ├── JellyfinTypes.hpp      # JellyfinTicks, MediaSource, MediaStream, Items
│   │   │   ├── DeviceProfile.hpp/.cpp # RX 7600 + mpv DeviceProfile builder
│   │   │   ├── DiscoveryClient.hpp/.cpp
│   │   │   └── JellyfinClient.hpp/.cpp
│   │   ├── session/
│   │   │   ├── ICredentialStore.hpp
│   │   │   └── SessionManager.hpp/.cpp
│   │   └── playback/
│   │       ├── IPlaybackBackend.hpp
│   │       └── PlaybackController.hpp/.cpp
│   ├── backend/
│   │   ├── mpv/
│   │   │   ├── CMakeLists.txt
│   │   │   ├── MpvBackend.hpp/.cpp    # libmpv handle, VA-API, PipeWire, tracks
│   │   │   └── MpvVideoItem.hpp/.cpp  # QQuickFramebufferObject + WL_DISPLAY EGL
│   │   └── keychain/
│   │       └── QtKeychainStore.hpp/.cpp
│   ├── platform/
│   │   └── linux/
│   │       ├── CMakeLists.txt
│   │       ├── MprisService.hpp/.cpp  # org.mpris.MediaPlayer2
│   │       ├── WaylandIdleInhibitor.hpp/.cpp
│   │       └── NotificationService.hpp/.cpp
│   └── ui/
│       ├── CMakeLists.txt             # qt_add_qml_module (QML_ELEMENT / qmllint)
│       ├── models/
│       │   ├── AppViewModel.hpp/.cpp
│       │   ├── MediaListModel.hpp/.cpp
│       │   ├── DetailViewModel.hpp/.cpp
│       │   ├── PlayerViewModel.hpp/.cpp
│       │   └── ArtworkImageProvider.hpp/.cpp
│       └── qml/
│           ├── Main.qml
│           ├── components/            # MediaCard, MediaRow, TrackSelector, PlayerOsd
│           └── pages/                 # ConnectPage, HomePage, LibraryPage, DetailPage,
│                                      # SearchPage, PlayerPage, SettingsPage
└── tests/
    ├── CMakeLists.txt
    ├── mock_server/
    │   └── MockJellyfinServer.hpp/.cpp
    ├── test_jellyfin_client.cpp
    ├── test_device_profile.cpp
    ├── test_playback_controller.cpp
    └── test_image_cache.cpp
```

---

## 10. Phased Implementation Roadmap & Feature Scope

### 10.1 Initial Release Scope (MVP) vs Postponed Features

| Included in Initial Release (v0.1–v0.4) | Explicitly Postponed (Post-MVP / v0.5+) |
| :--- | :--- |
| Server discovery (UDP `7359`), manual URL + TLS pinning | External standalone `mpv --vo=gpu-next --gpu-context=waylandvk` HDR10 passthrough backend |
| Password auth, Quick Connect, multi-profile switch, `QtKeychain` | WebSocket remote control (`Play` / `Playstate` commands from other Jellyfin clients) |
| Home screen: Continue Watching, Next Up, Recently Added | Music library & audio-only mini-player |
| Movie & TV Series libraries (paginated grid, sort/filter) | Live TV / DVR guide |
| Media detail pages (metadata, cast/genres, seasons & episodes, resume vs restart) | Trickplay / BIF scrubbing thumbnails & Intro Skipper plugin integration |
| Debounced global Search (movies, series, episodes) | Offline downloads / local transcode sync |
| Embedded `libmpv` playback (VA-API + PipeWire + `libass`), resume, progress reporting | Floating Picture-in-Picture window (matching Hyprland PiP title rule) |
| Runtime Audio & Subtitle track switching (embedded + external), basic Settings | SyncPlay group watching & advanced raw `mpv.conf` editor |

### 10.2 Phased Implementation Milestones

| Phase | Scope | Verification & Exit Criteria |
| :--- | :--- | :--- |
| **Phase 1: Skeleton, Theme & Core Client** | CMake + C++20 + `qt_add_qml_module`, `QApplication` + `org.kde.desktop` + `Kirigami.Theme` window, `JellyfinClient`, `DiscoveryClient`, `SessionManager` (`QtKeychain`), `MockJellyfinServer`. | App launches natively on Wayland inheriting `Darkly` + `MaterialYouDark` + `Google Sans Flex` + `breeze-plus-dark`; `ctest` passes auth/discovery/DTO tests against `MockJellyfinServer`. |
| **Phase 2: Browsing, Caching & Detail Views** | `HomePage` (Continue Watching, Next Up, Latest), `LibraryPage` (paginated `MediaListModel`), `DetailPage` (Movie + Series/Seasons/Episodes), `SearchPage`, `ArtworkImageProvider` + SQLite/LRU cache. | Smooth 180Hz scrolling on `HDMI-A-1`; artwork loads asynchronously with `tag`-based cache hits; verified against local `jellyfin-server 12.4-1` and `MockJellyfinServer`. |
| **Phase 3: MPV Playback & Progress Sync** | `MpvBackend` (`MPV_RENDER_PARAM_WL_DISPLAY` + VA-API + PipeWire), `MpvVideoItem` + QML `PlayerOsd`, `PlaybackController` (`PlaybackInfo` Direct Play / HLS Transcode, 10s `Progress`, `Stopped`, `ActiveEncodings` cleanup), audio/subtitle switching, resume. | 4K HEVC 10-bit & AV1 decode confirmed via VA-API (low CPU); resume/progress/stop verified in automated `PlaybackController` tests and live Jellyfin dashboard. |
| **Phase 4: Hyprland & Desktop Polish** | `MprisService` (`playerctl` + Quickshell media widget), `WaylandIdleInhibitor` (`zwp_idle_inhibit_manager_v1`), fullscreen + keyboard shortcuts, `SettingsPage`, `xdg-desktop-portal` external subtitle picker. | Idle inhibitor prevents `hypridle` screen blanking during playback; `playerctl play-pause` works; theme updates live when wallpaper changes via `matugen`. |
| **Phase 5: Packaging & Hardening** | `packaging/arch/PKGBUILD`, `.desktop`, AppStream XML, SVG icon, ASan/UBSan test run, multi-monitor fractional-scaling QA. | `makepkg -si` builds cleanly and passes `ctest` inside `check()`. |

---

## 11. Known Technical Risks & Unresolved Questions

### 11.1 Technical Risks

| Risk | Severity | Impact | Mitigation |
| :--- | :---: | :--- | :--- |
| **Embedded `libmpv` GL vs Native Wayland HDR10** | **High** | `libmpv 2.6.0` lacks an external Vulkan/`gpu-next` render API, so embedded playback tonemaps HDR → SDR instead of passing `wp_color_manager_v1` HDR10 metadata. | Deliver crisp `libplacebo` / `mpv` tone-mapping in MVP (`HDMI-A-1` runs `srgb` preset today); keep `IPlaybackBackend` clean so Phase 2+ can add an optional external `mpv --vo=gpu-next --gpu-context=waylandvk --target-colorspace-hint=yes` mode. |
| **`QQuickWindow::setGraphicsApi(OpenGL)` + Qt 6.12 + Darkly** | Medium | Requires Qt Quick to use the OpenGL RHI backend instead of Vulkan for `libmpv` FBO sharing. | Validate in Phase 1 prototype with `Darkly`, `qqc2-desktop-style`, and fractional scaling (`wp_fractional_scale_v1`). |
| **VA-API EGL Interop & Thread Teardown Crashes** | Medium | Calling `mpv_render_context_free()` on the wrong thread or omitting `MPV_RENDER_PARAM_WL_DISPLAY` / `LC_NUMERIC=C` causes crashes or silent CPU fallback. | Enforce strict `QQuickFramebufferObject::Renderer` destruction order (`releaseResources` / `QSGRenderThread`), verify `hwdec-current` == `vaapi` in logs, and support `vaapi-copy` fallback toggle in Settings. |
| **Jellyfin Server API Drift (`10.10` / `10.11` / `12.x`)** | Medium | Subtle DTO field or query behavior differences across server versions (e.g., `Items/Resume` requiring `MediaTypes=Video`). | Inspect local `jellyfin-server 12.4-1` Swagger JSON before Phase 1 DTO generation; test against both `MockJellyfinServer` and real local server. |
| **Hyprland Rules Interaction (`suppress_event = "maximize"`, `dim_inactive`)** | Low | Tiling / `suppress_event = "maximize"` ignores XDG maximize; `dim_inactive` dims unfocused windows. | Use `xdg_toplevel.set_fullscreen` for fullscreen and in-window theater mode rather than maximize; keep standard window class/title so user Hyprland rules behave predictably. |
| **External ASS Subtitle Fonts & HLS Track Switching** | Low | Switching audio or non-client subtitles during HLS transcode requires reloading `TranscodingUrl` at the current timestamp. | Advertise full `Embed` + `External` subtitle formats in `DeviceProfile` so `libass` handles styling client-side; handle HLS `PlaybackInfo` renegotiation cleanly in `PlaybackController`. |

### 11.2 Finalized Phase 0 Decisions

All Phase 0 design choices have been confirmed for Phase 1 kickoff:

| Decision Area | Confirmed Selection | Rationale / Scope |
| :--- | :--- | :--- |
| **Application Name & ID** | **`JellyfinQt`** (`jellyfinqt`, `org.jellyfinqt.JellyfinQt`, `Client="JellyfinQt"`) | Consistent across CMake target, `.desktop`, AppStream metadata, XDG paths, and Jellyfin `MediaBrowser` auth headers. |
| **MPV Integration Layer** | **Direct `libmpv` (`2.6.0`)** behind `IPlaybackBackend` | Deterministic render-thread teardown, direct `MPV_RENDER_PARAM_WL_DISPLAY` VA-API EGL control, and clean mockability. |
| **Target Jellyfin Server** | **Local `jellyfin-server 12.4-1`** (HTTP localhost/LAN primary) | Enables direct Swagger verification in Phase 1 while keeping standard URL normalization for HTTPS/reverse proxies. |
| **HDR Strategy (v0.1)** | **`mpv` HDR→SDR tone-mapping** | Suits current SDR content and `AOC 24G4` (`srgb` preset); external `gpu-next` (`waylandvk`) HDR10 passthrough remains deferred post-MVP. |
| **Test Framework** | **`Qt6::Test` (`QTest`)** | Ships in `qt6-base` (zero extra dependency) with native `QSignalSpy` and Qt event-loop support for async HTTP/playback/mock-server tests. |

---

## Upstream Documentation & Source Repositories

- **Qt 6 & Qt Quick / Wayland:** <https://doc.qt.io/qt-6/>
- **KDE Frameworks 6 (`Kirigami`, `qqc2-desktop-style`, `KColorScheme`, `KIconThemes`):**
  - <https://develop.kde.org/frameworks/kirigami/>
  - <https://invent.kde.org/frameworks/qqc2-desktop-style>
  - <https://invent.kde.org/frameworks/kcolorscheme>
  - <https://invent.kde.org/frameworks/kiconthemes>
- **MPV & MpvQt:**
  - <https://mpv.io/> · <https://github.com/mpv-player/mpv>
  - <https://invent.kde.org/libraries/mpvqt>
- **Jellyfin:**
  - <https://api.jellyfin.org/> · <https://github.com/jellyfin/jellyfin> · <https://github.com/jellyfin/jellyfin-sdk-typescript>
- **Desktop / Theme Ecosystem:**
  - Hyprland: <https://wiki.hypr.land/> · <https://github.com/hyprwm/Hyprland>
  - `end-4/dots-hyprland` (`illogical-impulse`): <https://github.com/end-4/dots-hyprland>
  - `matugen`: <https://github.com/InioX/matugen>
  - `kde-material-you-colors`: <https://github.com/luisbocanegra/kde-material-you-colors>
  - `Darkly`: <https://github.com/Bali10050/darkly>
  - `QtKeychain`: <https://github.com/frankosterfeld/qtkeychain>
  - Wayland Protocols: <https://wayland.app/protocols/>
  - MPRIS2 Spec: <https://specifications.freedesktop.org/mpris-spec/latest/>
