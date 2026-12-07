# 3. Jellyfin API Coverage & Protocol Strategy

This document specifies how the client communicates with Jellyfin servers, why a custom lean C++20 `Qt6::Network` client is recommended over existing libraries, and every endpoint/protocol contract required for MVP and near-term growth.

---

## 5. Jellyfin API Coverage

### 5.1 Client Library Assessment

| Option | Status & Stack | Assessment |
| :--- | :--- | :--- |
| **Official C++ / Qt SDK** | None exists | Jellyfin officially maintains SDKs for TypeScript (`@jellyfin/sdk`), Kotlin, and Swift—not C++. |
| **`jellyfin-desktop` / `jellyfin-media-player`** | C++ + Qt + `QtWebEngine` (`jellyfin-web`) | Explicitly excluded (WebView/WebEngine-based). |
| **`jellyfin-qt` / Sailfin** | Community Qt/QML client (Sailfish OS heritage) | Small community project coupled to its own conventions/Qt5 roots; less maintained than writing a clean, targeted Qt 6 C++20 client. |
| **Custom Lean C++20 `Qt6::Network` Client *(Recommended)*** | `QNetworkAccessManager` + `QJsonDocument` + `QWebSocket` | Zero extra dependencies, strict OpenAPI alignment (verifiable locally against your installed `jellyfin-server 12.4-1` Swagger spec at `/api-docs/swagger`), full `Q_PROPERTY` / model integration, and trivial mocking in tests. |

### 5.2 Protocol Rules & Authentication Header

Modern Jellyfin (`10.10`, `10.11`, and `12.x`) removed legacy `/emby/*` and `/mediabrowser/*` route prefixes and tightened query-string token usage:

1. **Root API Paths Only:** Never prefix paths with `/emby/` or `/mediabrowser/`.
2. **Mandatory `Authorization` Header (`MediaBrowser` scheme):**
   ```http
   Authorization: MediaBrowser Client="JellyfinQt", Device="ArchHyprland", DeviceId="<persistent-uuid>", Version="0.1.0", Token="<access-token>"
   ```
   - Omit `Token="..."` only on unauthenticated endpoints (`/System/Info/Public`, `/Users/Public`, `/Users/AuthenticateByName`, `/QuickConnect/*`).
   - Never use deprecated `X-Emby-Token` or `X-Emby-Authorization`.
   - For `mpv` HTTP streaming URLs, pass the `Authorization` header via `mpv`'s `http-header-fields` option rather than appending `?api_key=` to URLs whenever possible.

### 5.3 Server Discovery & Connection

- **Local UDP Auto-Discovery (Port `7359`):**
  - Broadcast UDP datagram `"Who is JellyfinServer?"` on `255.255.255.255:7359` (`QUdpSocket`) with a short timeout (e.g., `1500 ms`).
  - Server responds with JSON: `{ "Address": "http://192.168.x.x:8096", "Id": "...", "Name": "...", "EndpointAddress": "..." }`.
  - *Limitation:* UDP broadcast does not cross subnets/VLANs or Docker bridge networks unless port `7359/udp` is mapped or `host` networking is used.
- **Manual URL & Handshake:**
  - Normalize user-entered URLs (try HTTPS / HTTP, preserve base path for reverse proxies like `/jellyfin`).
  - Validate connectivity and read server name, ID, and `Version` via `GET /System/Info/Public`.

### 5.4 Authentication & User Profiles

| Feature | Method & Endpoint | Request / Response Notes |
| :--- | :--- | :--- |
| **Public User List** | `GET /Users/Public` | Lists visible users for quick profile selection on login screen (may be empty if server hides users). |
| **Username + Password Login** | `POST /Users/AuthenticateByName` | Body: `{ "Username": "...", "Pw": "..." }`. Returns `AuthenticationResult` containing `AccessToken`, `ServerId`, `User` (`Id`, `Name`, `Policy`, `PrimaryImageTag`). |
| **Quick Connect Check** | `GET /QuickConnect/Enabled` | Returns boolean indicating if Quick Connect is active on the server. |
| **Quick Connect Initiate** | `POST /QuickConnect/Initiate` | Returns `{ "Secret": "...", "Code": "123456", "Authenticated": false }`. |
| **Quick Connect Poll** | `GET /QuickConnect/Connect?secret={secret}` | Poll every ~3s until `"Authenticated": true`. |
| **Quick Connect Exchange** | `POST /Users/AuthenticateWithQuickConnect` | Body: `{ "Secret": "..." }`. Exchanges secret for `AuthenticationResult` (`AccessToken` + `User`). |
| **Current User Profile** | `GET /Users/Me` | Refreshes active user metadata and avatar (`PrimaryImageTag`). |
| **Logout** | `POST /Sessions/Logout` | Revokes server session token and wipes credential from `QtKeychain`. |

- **Credential Persistence:** Persist only `(serverId, serverUrl, userId, username, deviceId)` in non-sensitive app config (`~/.config/<app>/servers.json`), and store `AccessToken` exclusively in the system keyring via `QtKeychain` (`qtkeychain-qt6`).

### 5.5 Home Screen, Library Browsing, Movies, TV & Search

| Feature | Method & Endpoint | Key Parameters & Implementation Notes |
| :--- | :--- | :--- |
| **User Libraries (Views)** | `GET /Users/{userId}/Views` | Returns top-level folders (`CollectionType`: `movies`, `tvshows`, `boxsets`, etc.). |
| **Continue Watching** | `GET /Users/{userId}/Items/Resume` | **Always pass `MediaTypes=Video`**, `Limit=24`, `Fields=PrimaryImageAspectRatio,Overview,MediaSources`, `EnableImageTypes=Primary,Backdrop,Thumb`. Explicit `MediaTypes=Video` prevents ORM scan slowdowns observed in Jellyfin `10.11+`. |
| **Next Up (TV Episodes)** | `GET /Shows/NextUp` | Query: `UserId={userId}&Limit=24&Fields=PrimaryImageAspectRatio,Overview`. |
| **Recently Added** | `GET /Users/{userId}/Items/Latest` | Query: `ParentId={libraryId}&Limit=20&Fields=PrimaryImageAspectRatio,Overview`. |
| **Library Grid (Paginated)** | `GET /Users/{userId}/Items` | Query: `ParentId={libraryId}&Recursive=true&IncludeItemTypes=Movie,Series&StartIndex={n}&Limit=60&SortBy=SortName&SortOrder=Ascending&Fields=PrimaryImageAspectRatio,ProductionYear,CommunityRating,UserData`. |
| **Media Item Detail** | `GET /Users/{userId}/Items/{itemId}` | Full metadata (`Overview`, `Genres`, `People`, `Studios`, `RunTimeTicks`, `MediaSources`, `MediaStreams`, `UserData.PlaybackPositionTicks`, `UserData.Played`). |
| **TV Seasons** | `GET /Shows/{seriesId}/Seasons` | Query: `UserId={userId}&Fields=ItemCounts,UserData`. |
| **TV Episodes** | `GET /Shows/{seriesId}/Episodes` | Query: `UserId={userId}&SeasonId={seasonId}&Fields=Overview,MediaSources,UserData`. |
| **Search** | `GET /Users/{userId}/Items` | Query: `SearchTerm={q}&Recursive=true&IncludeItemTypes=Movie,Series,Episode,Person&Limit=50` (debounce 300ms in UI). |
| **Watched Toggle (Post-MVP/Detail)** | `POST /Users/{userId}/PlayedItems/{itemId}` / `DELETE` | Marks item played/unplayed directly from detail view. |

- **Time Units (`Ticks`):** Jellyfin represents all durations and playback positions in **100-nanosecond ticks** (`1 second = 10,000,000 ticks`). Represent this as a strong C++20 type (`struct JellyfinTicks { int64_t value; };`) with explicit `toSeconds()` / `fromSeconds()` helpers to prevent unit bugs.

### 5.6 Metadata & Artwork Fetching

- **Endpoint:** `GET /Items/{itemId}/Images/{imageType}` (`Primary`, `Backdrop`, `Thumb`, `Logo`, `Banner`).
- **Parameters:** `fillWidth` / `maxWidth` (request exact DPR-aware size, e.g., `400`px for posters, `1920`px for backdrops), `quality=90`, and `tag={imageTag}`.
- **Caching Key:** Include `tag` in the local cache key `(serverId, itemId, imageType, tag, maxWidth)` so artwork is immutable and never needs revalidation unless `tag` changes.
- **Instant Placeholders:** Jellyfin DTOs include `ImageBlurHashes` (`Primary`, `Backdrop`, etc.) which can optionally provide smooth low-cost placeholders while images load asynchronously via `QQuickAsyncImageProvider`.

### 5.7 PlaybackInfo, `DeviceProfile`, Direct Play, Direct Stream & Transcoding

#### Step 1 — Report Session Capabilities (Once per Session)
`POST /Sessions/Capabilities/Full` declaring `PlayableMediaTypes: ["Video"]`, `SupportsMediaControl: false` (or `true` once WebSocket remote control is added), `SupportsPersistentIdentifier: true`.

#### Step 2 — Request Playback Plan (`POST /Items/{itemId}/PlaybackInfo`)
Send `{ "UserId": "...", "MediaSourceId": "...", "StartTimeTicks": ..., "MaxStreamingBitrate": ..., "AudioStreamIndex": ..., "SubtitleStreamIndex": ..., "DeviceProfile": { ... } }`.

Because playback runs on **`libmpv 2.6.0` + FFmpeg 9.1 + AMD RX 7600 VA-API**, the client's `DeviceProfile` should accurately advertise `mpv`'s full native capabilities so the server **never unnecessarily transcodes**:

- **`DirectPlayProfiles` (Video):**
  - Containers: `mkv,mp4,mov,m4v,webm,ts,m2ts,avi,flv`
  - VideoCodecs: `h264,hevc,av1,vp9,vp8,mpeg4,mpeg2video,vc1` (RX 7600 VA-API handles `h264`, `hevc` 8/10-bit, `vp9` 8/10-bit, `av1` 8/10-bit; FFmpeg CPU handles legacy codecs).
  - AudioCodecs: `aac,ac3,eac3,dts,dca,truehd,flac,opus,vorbis,mp3,pcm_s16le,pcm_s24le`
- **`TranscodingProfiles` (Video fallback when bitrate-capped or incompatible):**
  - Container: `ts` (or `mp4` fMP4), `Protocol: "hls"`, `VideoCodec: "h264,hevc"`, `AudioCodec: "aac,ac3,opus"`, `Context: "Streaming"`, `BreakOnNonKeyFrames: true`.
- **`SubtitleProfiles`:**
  - `Embed`: `srt`, `ass`, `ssa`, `subrip`, `pgssub`, `dvdsub`, `dvbsub`, `vtt`, `mov_text`, `webvtt` (`libass` + `mpv` render bitmap and styled ASS subtitles natively without server burn-in!).
  - `External`: `srt`, `ass`, `ssa`, `vtt`, `sub`, `smi`.

#### Step 3 — Resolve Playback Mode from `MediaSource`

| Mode | Server Response Condition | Stream URL & Behavior |
| :--- | :--- | :--- |
| **Direct Play** | `SupportsDirectPlay == true` | `GET /Videos/{itemId}/stream?static=true&mediaSourceId={id}&tag={eTag}` — zero server transcoding; byte-range HTTP seeking works natively in `mpv`. |
| **Direct Stream (Remux)** | `!SupportsDirectPlay && SupportsDirectStream` | `GET /Videos/{itemId}/stream.{container}?mediaSourceId={id}&...` or `TranscodingUrl` — server remuxes container without video re-encode. |
| **Server Transcode** | `SupportsTranscoding && !TranscodingUrl.isEmpty()` | Play `{serverBaseUrl}{TranscodingUrl}` (`.../master.m3u8`). On stop or quality switch, call `DELETE /Videos/ActiveEncodings?deviceId={deviceId}&playSessionId={playSessionId}` to free server FFmpeg immediately. |

### 5.8 Audio & Subtitle Track Selection

- **In Direct Play:** All embedded tracks exist in the container. Map Jellyfin `MediaStream.Index` (for `Type == "Audio"` / `Type == "Subtitle"`) to `mpv` stream order (`aid` / `sid` 1-based per track type, matched cleanly by stream order or codec/language) and load `IsExternal` subtitle streams via `mpv` command `sub-add <url> select <title> <lang>`.
- **In HLS Transcode:** Changing audio track—or switching to a subtitle format that requires server burn-in—requires re-posting `POST /Items/{itemId}/PlaybackInfo` with the newly chosen `AudioStreamIndex` / `SubtitleStreamIndex` and current `StartTimeTicks`, reloading `TranscodingUrl` at the current timestamp.

### 5.9 Playback Progress Reporting & Real-Time Sync

| Event | Endpoint | Payload Fields |
| :--- | :--- | :--- |
| **Started** | `POST /Sessions/Playing` | `ItemId`, `MediaSourceId`, `PlaySessionId`, `PlayMethod` (`DirectPlay`/`DirectStream`/`Transcode`), `PositionTicks`, `IsPaused`, `AudioStreamIndex`, `SubtitleStreamIndex`, `VolumeLevel`, `CanSeek`. |
| **Heartbeat / State Change** | `POST /Sessions/Playing/Progress` | Sent every **10 seconds** while playing, plus immediately on `Pause`, `Unpause`, `Seek` (`EventName`: `"timeupdate"`, `"pause"`, `"unpause"`). |
| **Stopped** | `POST /Sessions/Playing/Stopped` | `ItemId`, `MediaSourceId`, `PlaySessionId`, `PositionTicks` (final position so server saves resume point & watched threshold). |

- **WebSocket (`wss://.../socket?api_key={token}&deviceId={deviceId}` via `Qt6::WebSockets`):**
  - Keep the WebSocket transport hook in `core/jellyfin/` from Day 1 (handling `KeepAlive` pings and `UserDataChanged` events to refresh Continue Watching automatically), while deferring inbound remote-control (`Play` / `Playstate` commands from other Jellyfin clients) to Phase 2.

### 5.10 Known Protocol Limitations & Development Mock Strategy

1. **Primary v0.1 Target & TLS:** The primary target for v0.1 is the locally installed **`jellyfin-server 12.4-1`** instance (HTTP over `localhost` / LAN), while still normalizing HTTPS URLs and supporting user-approved TLS certificate pinning (`QSslError` fingerprint storage per server) if a reverse proxy is used later.
2. **Server Version Drift (`10.10` / `10.11` / `12.x`):** Because **`jellyfin-server 12.4-1`** is installed locally, Phase 1 can directly inspect its live `/api-docs/swagger/v1/swagger.json` to lock DTO field names and optional nullability before writing serializers.
3. **Mock Jellyfin Server for Development & Automated Tests:**
   - Implement a lightweight in-process `MockJellyfinServer` using `QTcpServer` (or `QHttpServer` if enabled, though raw `QTcpServer` needs zero extra Qt modules) inside `tests/mock_server/`.
   - Serves deterministic fixture JSON (`/System/Info/Public`, `/Users/AuthenticateByName`, `/QuickConnect/*`, `/Users/{id}/Views`, `/Items/Resume`, `/Items/{id}/PlaybackInfo`, `/Sessions/Playing*`), validates `Authorization: MediaBrowser ...` headers on every request, records progress reports for assertions, and can serve a tiny valid `.mkv`/`.mp4` byte-range stream for end-to-end `MpvBackend` integration tests.

---

## Upstream Documentation & Source Links

- Jellyfin Official API Portal: <https://api.jellyfin.org/>
- Jellyfin Server Repository (OpenAPI generator & controllers): <https://github.com/jellyfin/jellyfin>
- Jellyfin Official TypeScript SDK (reference DTO schemas): <https://github.com/jellyfin/jellyfin-sdk-typescript>
- Jellyfin Networking & Discovery Docs: <https://jellyfin.org/docs/general/networking/>
- `QtKeychain` Repository: <https://github.com/frankosterfeld/qtkeychain>
