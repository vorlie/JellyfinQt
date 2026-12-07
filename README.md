# JellyfinQt

A native Linux desktop client for [Jellyfin](https://jellyfin.org/) built with **C++20**, **Qt 6 / Kirigami**, and embedded **`libmpv`**. Works across modern Linux distributions (Qt 6.8+, Wayland or X11) while inheriting your active desktop theme.

> Built with [Antigravity](https://antigravity.google/).

## Features

- **Native Desktop Theme Integration:** Inherits your active Qt 6 style (`org.kde.desktop` / `QT_QPA_PLATFORMTHEME=kde` or `Fusion` fallback), color scheme, system icon theme, and typography without hardcoded palettes or fonts.
- **Server Connection & Session Management:** UDP LAN server discovery, URL normalization, username/password login, Quick Connect approval flow, and secure token storage via `QtKeychain` (KWallet / GNOME Keyring / `libsecret`).
- **Library Browsing & Caching:** Home screen (Continue Watching, Next Up, Recently Added), paginated movie/series/collections grids, detail pages (seasons, episodes, collections, chapters, resume/restart), debounced search, in-memory + disk artwork LRU cache, and SQLite WAL metadata cache.
- **Embedded `libmpv` Playback:** Hardware-accelerated video decoding (`hwdec=auto-safe`: VA-API on AMD/Intel with zero-copy Wayland EGL interop, NVDEC on NVIDIA), PipeWire/PulseAudio/ALSA audio output, HDR-to-SDR tone-mapping (`bt.2446a`), chapter markers & menu, previous/next episode controls, runtime audio & subtitle track switching, `xdg-desktop-portal` external subtitle picker, and Jellyfin `PlaybackInfo` / `Progress` / `Stopped` sync.
- **Desktop & Discord Integration:** Native `zwp_idle_inhibit_manager_v1` idle inhibition (with `org.freedesktop.ScreenSaver` D-Bus fallback), MPRIS2 (`org.mpris.MediaPlayer2.JellyfinQt`), desktop notifications, and native Discord Rich Presence over local IPC (displays the built-in JellyfinQt icon or public HTTPS server artwork by default, with an optional Imgur Client ID setting in **Settings -> Discord Rich Presence** for local-server covers).

## Dependencies

Requires **Qt 6.8+**, **KDE Frameworks 6** (`Kirigami`, `KIconThemes`), **`libmpv`**, **`Qt6Keychain`**, **`wayland-client`** / **`wayland-protocols`**, and **`hicolor-icon-theme`**.

**Arch Linux:**

**Build dependencies:**
- `cmake`, `ninja`, `pkgconf`, `wayland-protocols`

**Runtime dependencies:**
- `qt6-base`, `qt6-declarative`, `qt6-wayland`, `qt6-svg`, `qt6-imageformats`
- `kirigami`, `kiconthemes`, `mpv`, `qtkeychain-qt6`, `wayland`, `hicolor-icon-theme`
- Recommended (`optdepends`): `qqc2-desktop-style`, `plasma-integration`, `qt6-avif-image-plugin`, `pipewire`

## Building & Testing

Configure, build, lint QML, and run the automated `Qt6::Test` suite (backed by an in-process `MockJellyfinServer`):

```bash
# RelWithDebInfo build + tests
cmake --preset relwithdebinfo
cmake --build --preset relwithdebinfo
cmake --build --preset relwithdebinfo --target jellyfinqt_ui_qmllint
ctest --preset relwithdebinfo

# Debug build + tests
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

# ASan + UBSan build + tests
cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan
```

Run the compiled binary directly:

```bash
./build/relwithdebinfo/src/app/jellyfinqt
```

## Player Keyboard Shortcuts

| Key / Action | Effect |
| :--- | :--- |
| `Space` / `K` | Play / Pause |
| `Left` / `Right` | Seek -10s / +10s |
| `Up` / `Down` | Volume +5% / -5% |
| `PageUp` / `PageDown` | Next / Previous chapter |
| `Shift+N` / `Shift+P` | Next / Previous episode |
| `M` | Toggle mute |
| `F` / Double-click | Toggle fullscreen |
| `Esc` | Exit fullscreen, or stop playback and return |

## Hyprland Tips

- JellyfinQt uses native `xdg_toplevel` fullscreen (`F` or double-click) so `hypridle` inhibition (`zwp_idle_inhibit_manager_v1`) and fullscreen rules work cleanly.
- If you theme Qt via `QT_QPA_PLATFORMTHEME=kde`, JellyfinQt picks up palette, icon theme, and font updates automatically alongside `org.kde.desktop`.

## Arch Linux Packaging

Build and install the package locally via `makepkg`:

```bash
cd packaging/arch
makepkg -si
```

## Nix / NixOS (Flake)

Run directly from a local checkout (or from a remote flake with `nix run github:vorlie/JellyfinQt`):

```bash
nix run
```

Build the package or enter the development shell:

```bash
# Build into ./result/bin/jellyfinqt
nix build

# Enter a shell with CMake, Ninja, Qt 6, KF6, libmpv, and dev tools
nix develop
```

To install `jellyfinqt` in a NixOS configuration using the flake overlay:

```nix
{
  inputs.jellyfinqt.url = "github:vorlie/JellyfinQt";
  # ...
  nixpkgs.overlays = [ inputs.jellyfinqt.overlays.default ];
  environment.systemPackages = [ pkgs.jellyfinqt ];
}
```

## Architecture Documentation

See [research/README.md](research/README.md) for the environment analysis, Qt 6 / `libmpv` evaluation, Jellyfin API notes, and architecture proposal.

## Feedback & Issues

JellyfinQt was originally built and tested on Arch Linux + Hyprland. While it targets standard Qt 6, Kirigami, `libmpv`, and FreeDesktop/Wayland APIs across Linux distributions, please open an issue if you run into bugs or distro/desktop-specific quirks.

## License

Licensed under the GNU General Public License v3.0 or later ([LICENSE](LICENSE)).
