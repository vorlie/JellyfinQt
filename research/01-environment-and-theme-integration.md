# 1. Desktop Environment Inspection & end-4 / Impulse Theme Integration

This document records the verified state of the host Arch Linux + Hyprland + `end-4` / `illogical-impulse` environment inspected on **2026-11-29** (read-only; no configuration files were modified) and defines how a native Qt 6 / QML Jellyfin client inherits its appearance seamlessly.

---

## 1. Desktop Environment Inspection

### 1.1 OS, Kernel, Hardware & Build Toolchain

| Component | Verified Value / Version |
| :--- | :--- |
| **OS** | Arch Linux (rolling) |
| **Kernel** | `7.3.6-zen1-1-zen` (`x86_64`) |
| **GPU** | AMD Radeon RX 7600 (`Navi 33`, `0x1002:0x7480`, `radeonsi` / `RADV`) |
| **Mesa / Vulkan / VA-API** | `mesa 1:26.3.1-3`, `vulkan-radeon 1:26.3.1-3` (Vulkan `1.4.363`), `libva 2.24.1-1` (VA-API `1.24`) |
| **Audio** | `pipewire 1:1.6.12-1`, WirePlumber, `pipewire-pulse`, `pipewire-alsa`, `pipewire-jack` |
| **C++ Toolchain** | `gcc 16.2.1`, `clang 23.1.5`, `cmake 4.5.1-1`, `ninja 1.13.2-3`, `extra-cmake-modules 6.32.0-1` |
| **Media Stack** | `mpv 1:0.42.0-3` (`libmpv 2.6.0`), `libplacebo 7.387.0-1`, `ffmpeg 2:9.1-2` |
| **Local Jellyfin** | `jellyfin-server 12.4-1`, `jellyfin-web 12.4-1`, `jellyfin-ffmpeg 1:8.1.3p2-3` |

### 1.2 Hyprland Compositor & Configuration

- **Version:** `hyprland 0.57.2-2` (built against `Aquamarine 0.16.0`, `Hyprgraphics 0.7.0`, `Hyprutils 0.14.4`, `Hyprcursor 0.1.14`, `Hyprlang 0.6.8`).
- **Configuration Format:** This setup uses Hyprland's **Lua** configuration entrypoint (`~/.config/hypr/hyprland.lua`) sourcing:
  - `~/.config/hypr/hyprland/{lib,services,env,execs,general,rules,colors,keybinds}.lua`
  - `~/.config/hypr/custom/{env,execs,general,rules,keybinds,monitors,variables}.lua`
  - `~/.config/hypr/monitors.lua` and `~/.config/hypr/rules.lua`
  - `~/.config/hypr/hyprland/shellOverrides/main.lua`
- **Active Monitor (`hyprctl monitors` + `~/.config/hypr/monitors.lua`):**
  - Output: `HDMI-A-1` — AOC `24G4` (`530x300 mm`), `1920x1080@180.003Hz` at `0x0`, `scale = 1`, `currentFormat: XRGB8888`, `vrr: false` (`vrrCapable: yes`), `cm = "auto"` (`colorManagementPreset: srgb`), `sdrBrightness: 1`, `sdrSaturation: 1.15`.
  - Hardware capabilities reported by DRM: `hdr: yes`, `chroma: yes`, `bt2020: yes`, `vrrCapable: yes`.
- **Window & Rendering Rules Relevant to a Media Client (`~/.config/hypr/hyprland/general.lua` & `rules.lua`):**
  - `general`: `gaps_in = 4`, `gaps_out = 5`, `border_size = 1`, `allow_tearing = true`.
  - `decoration`: `rounding = 18`, `rounding_power = 2.5` (gentle squircle), `dim_inactive = true` (`dim_strength = 0.05`), `blur.enabled = true`.
  - **Global Blur Override:** `hl.window_rule({match = {class = ".*" }, no_blur = true })` — normal windows have compositor blur disabled (blur is reserved for Quickshell layer surfaces).
  - **No Shadow on Tiled Windows:** `hl.window_rule({match = {float = 0 }, no_shadow = true})`.
  - **Maximize Suppression:** `hl.window_rule({match = {class = ".*" }, suppress_event = "maximize"})` — apps must not rely on XDG maximize state for "theater" UX; use proper Hyprland fullscreen (`xdg_toplevel.set_fullscreen`) or in-window theater mode.
  - **Fullscreen Focus:** `misc.on_focus_under_fullscreen = 2` (new windows/dialogs spawned while fullscreened unfullscreen or activate predictably).
  - **XWayland:** `xwayland.force_zero_scaling = true` (reinforces why Wayland-native rendering is essential).
  - **Built-in PiP Rules:** Matches `title = "^([Pp]icture[-\\s]?[Ii]n[-\\s]?[Pp]icture)(.*)$"` with `float = true`, `pin = true`, `keep_aspect_ratio = true`, `size = 25%`, bottom-right positioning.

### 1.3 Session Environment Variables

Verified from `env` and `~/.config/hypr/hyprland/env.lua`:

| Variable | Value | Effect on Qt / Wayland Applications |
| :--- | :--- | :--- |
| `XDG_SESSION_TYPE` | `wayland` | Wayland session active (`WAYLAND_DISPLAY=wayland-1`). |
| `XDG_CURRENT_DESKTOP` | `Hyprland` | Portal routing selects `hyprland-portals.conf`. |
| `DESKTOP_SESSION` | `hyprland` | Session identifier. |
| `QT_QPA_PLATFORM` | `wayland;xcb` | Qt 6 prefers native `wayland` QPA plugin, falling back to `xcb`. |
| `QT_QPA_PLATFORMTHEME` | `kde` | **Critical:** Loads `KDEPlasmaPlatformTheme6.so` instead of `gtk3` or `xdgdesktopportal`. |
| `XDG_MENU_PREFIX` | `plasma-` | Used by KDE Frameworks/menus. |
| `EGL_PLATFORM` | `wayland` | EGL defaults to Wayland surface initialization. |
| `FC_FONTATIONS` | `1` | Fontconfig uses Fontations backend. |
| `QT_QUICK_CONTROLS_STYLE` | *(unset)* | Qt Quick Controls style is resolved dynamically via `KDEPlasmaPlatformTheme6` (`qqc2-desktop-style` → `Darkly`). |
| `QT_STYLE_OVERRIDE` | *(unset)* | No forced override; `kdeglobals` `[KDE] widgetStyle=Darkly` takes effect. |

### 1.4 Qt 6, Platform Themes, Styles & KDE Frameworks 6

- **Qt 6 Core & Modules (`6.12.1-1`):** `qt6-base`, `qt6-declarative`, `qt6-wayland`, `qt6-svg`, `qt6-imageformats`, `qt6-avif-image-plugin` (`0.10.1`), `qt6-shadertools`, `qt6-websockets`, `qt6-multimedia`, `qt6-5compat`. Also installed: `qtkeychain-qt6` (`0.18.0-1`).
- **Installed Qt 6 Platform Theme Plugins (`/usr/lib/qt6/plugins/platformthemes/`):**
  - `KDEPlasmaPlatformTheme6.so` (`plasma-integration 6.8.3-2`) — **active** via `QT_QPA_PLATFORMTHEME=kde`
  - `libqgtk3.so`
  - `libqxdgdesktopportal.so`
- **Installed Qt 6 Widget Styles (`/usr/lib/qt6/plugins/styles/`):**
  - `darkly6.so` (`darkly-bin 0.5.47-1`) — **active** (`widgetStyle=Darkly` in `~/.config/kdeglobals`, `~/.config/darklyrc` sets `WidgetDrawShadow=false`)
  - `breeze6.so` (`breeze 6.8.3-1`)
  - `oxygen6.so`
  - `UnionWidgetsStyle.so`
- **`qt6ct` & `Kvantum` Status:**
  - **Neither `qt6ct` nor `Kvantum` is installed.** (`~/.config/qt6ct` does not exist; `~/.config/Kvantum/kvantum.kvconfig` contains `theme=MaterialAdw` as an unused dotfile artifact, with no Kvantum Qt 6 style plugin present in `/usr/lib/qt6/plugins/styles/`.)
- **Installed Qt Quick Controls Styles (`/usr/lib/qt6/qml/QtQuick/Controls/` & `/usr/lib/qt6/qml/org/kde/`):**
  - `org.kde.desktop` (`qqc2-desktop-style 6.32.0-1`) — **active style bridged by `plasma-integration`**
  - `org.kde.breeze` (`qqc2-breeze-style 6.8.3-1`)
  - `Basic`, `Fusion`, `Imagine`, `Material`, `Universal`, `FluentWinUI3`, `Native`
- **Installed KDE Frameworks 6 (`6.32.0-1`):**
  - `kirigami` (`6.32.0-1`), `kirigami-addons` (`1.16.1-1`), `kcolorscheme`, `kiconthemes`, `kconfig`, `kconfigwidgets`, `kcoreaddons`, `kguiaddons`, `ki18n`, `kdbusaddons`, `knotifications`, `kitemmodels`, `kquickcharts`, `kquickimageeditor`, `ksvg`, `kwindowsystem`, `karchive`, `kwallet`, `kio`.
  - `plasma-meta` / `plasma-workspace` packages are also installed on disk (pulled or kept alongside `illogical-impulse-kde`), **but the active session is Hyprland + Quickshell**, not `plasmashell` or `kwin`.

### 1.5 GTK, Icons, Fonts & Portals

- **GTK 3 & GTK 4 (`~/.config/gtk-3.0/settings.ini`, `~/.config/gtk-4.0/settings.ini`, `gsettings`):**
  - `color-scheme`: `'prefer-dark'` (`gtk-application-prefer-dark-theme=true`)
  - `gtk-theme`: `'adw-gtk3-dark'` (`settings.ini` lists `Breeze` with `matugen`-generated `gtk.css` + `colors.css`)
  - `gtk-icon-theme-name`: `breeze-plus-dark`
  - `gtk-cursor-theme-name`: `breeze_cursors` (size `24`; `Bibata-Modern-Classic` is also installed via `illogical-impulse-bibata-modern-classic-bin`)
  - `gtk-font-name`: `Google Sans Flex, Medium 11`
- **Icon Themes (`/usr/share/icons/`):**
  - Active: `breeze-plus-dark` (`breeze-plus 6.28.0-1`, inherits `breeze-dark` / `breeze` / `hicolor`).
  - Available: `breeze`, `breeze-dark`, `breeze-plus`, `breeze-plus-dark`, `Adwaita`, `hicolor`.
- **Fonts & Typography (`~/.config/kdeglobals`, `~/.config/illogical-impulse/config.json`, `fc-match`):**
  - UI Font (`kdeglobals` `font`): `Google Sans Flex`, `11pt`, Medium (`500`)
  - Menu / Toolbar / WM Font: `Google Sans Flex`, `10pt`, Medium
  - Smallest Readable Font: `Google Sans Flex`, `9pt`, Medium
  - Monospace Font (`fixed`): `JetBrainsMono Nerd Font`, `11pt`, Regular (`400`)
  - Fontconfig generic defaults (`fc-match sans/serif/monospace`): `Noto Sans`, `Noto Serif`, `Noto Sans Mono`
  - `illogical-impulse-fonts-themes` also provides `Space Grotesk` (`otf-space-grotesk`), `Readex Pro` (`ttf-readex-pro`), `Rubik` (`ttf-rubik-vf`), and `Material Symbols` (`ttf-material-symbols-variable-git`).
- **XDG Desktop Portals (`~/.config/xdg-desktop-portal/hyprland-portals.conf`):**
  - `default = hyprland;gtk`
  - `org.freedesktop.impl.portal.FileChooser = kde` (Qt file dialogs natively invoke the KDE portal file chooser, styled by `Darkly` + `MaterialYouDark`).

---

## 2. Actual end-4 / Impulse Theme Integration Findings

### 2.1 How Qt 6 Applications Actually Inherit the Desktop Theme

Inspection of `~/.config/matugen/config.toml`, `~/.config/matugen/templates/kde/kde-material-you-colors-wrapper.sh`, `~/.config/quickshell/ii/scripts/colors/applycolor.sh`, and `~/.config/illogical-impulse/config.json` reveals the exact pipeline—and confirms `applycolor.sh` explicitly leaves a comment: `# Qt theming is already handled by kde-material-colors`.

```mermaid
flowchart LR
    W["Wallpaper Change / Theme Toggle<br/>(Quickshell switchwall.sh)"] --> M["matugen 4.2.0<br/>(~/.config/matugen/config.toml)"]
    M --> Q["colors.json &amp; material_colors.scss<br/>(Quickshell Shell UI)"]
    M --> C["color.txt (Seed Hex)<br/>~/.local/state/quickshell/user/generated/"]
    M --> G["gtk-3.0/gtk.css &amp; gtk-4.0/gtk.css"]
    M --> H["hyprland/colors.lua"]
    C --> KMW["kde-material-you-colors-wrapper.sh<br/>(reads gsettings color-scheme + scheme-variant)"]
    KMW --> KMC["kde-material-you-colors<br/>(Python venv)"]
    KMC --> CS["~/.local/share/color-schemes/<br/>MaterialYouDark.colors / MaterialYouLight.colors"]
    KMC --> KG["~/.config/kdeglobals<br/>(ColorScheme, [Colors:*], widgetStyle=Darkly, Icons, Fonts)"]
    KG --> PT["QT_QPA_PLATFORMTHEME=kde<br/>(KDEPlasmaPlatformTheme6.so)"]
    PT --> ST["QStyle: darkly6.so<br/>+ qqc2-desktop-style (org.kde.desktop)<br/>+ KColorScheme / KIconTheme"]
    ST --> APP["Qt 6 / Kirigami Application<br/>(Automatic Live Palette, Icons &amp; Fonts)"]
```

### 2.2 Live Design Tokens in `~/.config/kdeglobals` & `~/.local/state/quickshell/user/generated/colors.json`

Comparing `~/.config/kdeglobals` against `~/.local/state/quickshell/user/generated/colors.json` proves that **`kde-material-you-colors` already translates `matugen`'s Material 3 tokens into standard KDE/Qt `KColorScheme` roles** (notice the slight tone tuning for desktop legibility):

| Role / Surface | `colors.json` (`matugen`) | `~/.config/kdeglobals` (`MaterialYouDark`) | How Qt / Kirigami Reads It |
| :--- | :--- | :--- | :--- |
| **Main Window Surface** | `surface_container`: `#2b1b1d` | `[Colors:Window] BackgroundNormal`: `#29191c` | `Kirigami.Theme.backgroundColor` (`Window` set) / `QPalette::Window` |
| **Content / Media Grid View** | `surface_container_lowest`: `#180a0c` | `[Colors:View] BackgroundNormal`: `#1b0d10` | `Kirigami.Theme.backgroundColor` (`View` set) / `QPalette::Base` |
| **Alternate / Elevated Surface** | `surface_variant`: `#5a4043` | `[Colors:Window] BackgroundAlternate`: `#5a4044` | `Kirigami.Theme.alternateBackgroundColor` / `QPalette::AlternateBase` |
| **Buttons / Controls** | `surface_container_high`: `#362627` | `[Colors:Button] BackgroundNormal`: `#362628` | `Kirigami.Theme.backgroundColor` (`Button` set) / `QPalette::Button` |
| **Primary Accent / Selection** | `primary`: `#ffb2bb` | `[Colors:Selection] BackgroundNormal`: `#ffb2bf` | `Kirigami.Theme.highlightColor` / `QPalette::Highlight` |
| **Hover / Focus Decoration** | `primary`: `#ffb2bb` | `DecorationFocus` / `DecorationHover`: `#ffb2bf` | `Kirigami.Theme.focusColor` / `hoverColor` |
| **On-Accent Text** | `on_primary`: `#670022` | `[Colors:Selection] ForegroundNormal`: `#660027` | `Kirigami.Theme.highlightedTextColor` / `QPalette::HighlightedText` |
| **Primary Text** | `on_surface`: `#f8dcde` | `[Colors:View] ForegroundNormal`: `#f8dcdf` | `Kirigami.Theme.textColor` (`View` set) / `QPalette::Text` |
| **Muted / Secondary Text** | `on_surface_variant`: `#e2bec1` | `ForegroundInactive`: `#a9898d` / Window `ForegroundNormal`: `#e2bec2` | `Kirigami.Theme.disabledTextColor` / `opacity` variants |
| **Semantic Positive / Neutral / Negative** | `error`: `#ffb4ab` | `ForegroundPositive`: `#00e479`, `Neutral`: `#fcb38a`, `Negative`: `#ffb3b4` | `Kirigami.Theme.positiveTextColor` / `neutralTextColor` / `negativeTextColor` |
| **Icon Theme** | `breeze-plus-dark` | `[Icons] Theme=breeze-plus-dark` | `QIcon::fromTheme(...)` & `Kirigami.Icon` (auto-recolored monochrome SVGs) |
| **UI & Mono Fonts** | `Google Sans Flex` / `JetBrains Mono NF` | `font=Google Sans Flex,11,...`, `fixed=JetBrainsMono Nerd Font,11,...` | `QApplication::font()` / `QFontDatabase::FixedFont` |

> **Key Insight:** Because `~/.config/kdeglobals` already receives all Material You tokens, **the application must NOT parse `~/.local/state/quickshell/user/generated/colors.json` or `material_colors.scss`**. Doing so would create an `end-4`-only custom theme engine, break dark/light transitions via standard Qt palette events, and diverge from `Darkly` widget controls.

### 2.3 Theme Integration Rules for Implementation

1. **Let the Platform Theme Drive Style & Palette:**
   - Instantiate `QApplication` (required by `qqc2-desktop-style` to query `QStyle` such as `darkly6.so`).
   - Do **not** hardcode `QQuickStyle::setStyle("Breeze")` or `setStyle("Material")`. Only fall back to `org.kde.desktop` (if available) or `Fusion` when `QT_QUICK_CONTROLS_STYLE` is unset **and** `QT_QPA_PLATFORMTHEME` is neither `kde` nor `qt6ct`. On this system `QT_QPA_PLATFORMTHEME=kde` already resolves `org.kde.desktop` + `Darkly` automatically.
2. **Use Semantic Roles (`Kirigami.Theme` / `QPalette`), Never Literal Hex Colors:**
   - Use `Kirigami.Theme.colorSet: Kirigami.Theme.Window` for chrome/sidebars/toolbars, `Kirigami.Theme.View` for scrollable media grids/lists, `Kirigami.Theme.Complementary` for dark media overlays if needed, and `Kirigami.Theme.Selection` / `highlightColor` for active focus states.
   - Note: While video playback itself needs a black letterbox canvas (`#000000`) for optical contrast, all surrounding UI chrome, dialogs, cards, and settings pages must inherit `Kirigami.Theme` colors.
3. **Icons & Typography:**
   - Load icons via `icon.name: "..."` or `Kirigami.Icon { source: "..." }` using FreeDesktop / Breeze icon names (`view-list-icons`, `media-playback-start`, `audio-volume-high`, `configure`, etc.) so `KIconTheme` resolves `breeze-plus-dark` and recolors symbolic icons to `Kirigami.Theme.textColor`.
   - Use default `QApplication::font()` and `Kirigami.Heading` / `QFontDatabase::systemFont(QFontDatabase::FixedFont)` so `Google Sans Flex` and `JetBrainsMono Nerd Font` apply automatically.
4. **Live Reloading Without Plasma Daemon:**
   - `KDEPlasmaPlatformTheme6.so` watches `~/.config/kdeglobals` via `QFileSystemWatcher` / KDE config notifications and emits `QEvent::ApplicationPaletteChange` + `KColorScheme` updates without requiring `plasmashell`.
5. **No Plasma Runtime Lock-In:**
   - Linking `KF6::Kirigami`, `KF6::ColorScheme`, and `KF6::IconThemes` uses pure client-side libraries (`kirigami`, `kcolorscheme`, `kiconthemes`) and never spawns or requires `plasmashell`, `kwin`, or `kded6`. If launched on a minimal Wayland compositor without `plasma-integration`, the app gracefully falls back to `Fusion` + system `QPalette`.
