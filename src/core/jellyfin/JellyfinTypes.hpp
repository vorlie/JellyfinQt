#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <algorithm>
#include <compare>
#include <cstdint>
#include <optional>
#include <utility>

namespace jellyfinqt::core::jellyfin {

struct JellyfinTicks {
    static constexpr std::int64_t kTicksPerSecond = 10'000'000;

    std::int64_t value = 0;

    constexpr double toSeconds() const noexcept
    {
        return static_cast<double>(value) / static_cast<double>(kTicksPerSecond);
    }

    static constexpr JellyfinTicks fromSeconds(double seconds) noexcept
    {
        return JellyfinTicks{static_cast<std::int64_t>(seconds * static_cast<double>(kTicksPerSecond))};
    }

    auto operator<=>(const JellyfinTicks &) const = default;
};

struct ApiError {
    int httpStatus = 0;
    QString code;
    QString message;

    bool isUnauthorized() const noexcept
    {
        return httpStatus == 401;
    }
};

template <typename T>
class ApiResult {
public:
    static ApiResult<T> success(T value)
    {
        return ApiResult<T>(std::move(value));
    }

    static ApiResult<T> failure(ApiError error)
    {
        return ApiResult<T>(std::move(error));
    }

    bool ok() const noexcept
    {
        return m_value.has_value();
    }

    explicit operator bool() const noexcept
    {
        return ok();
    }

    const T &value() const
    {
        return *m_value;
    }

    T &value()
    {
        return *m_value;
    }

    const ApiError &error() const
    {
        return m_error;
    }

private:
    explicit ApiResult(T value)
        : m_value(std::move(value))
    {
    }

    explicit ApiResult(ApiError error)
        : m_error(std::move(error))
    {
    }

    std::optional<T> m_value;
    ApiError m_error;
};

struct Unit {};

struct ServerPublicInfo {
    QString id;
    QString serverName;
    QString version;
    QString localAddress;
    bool startupWizardCompleted = true;

    static ServerPublicInfo fromJson(const QJsonObject &obj)
    {
        ServerPublicInfo info;
        info.id = obj.value(QStringLiteral("Id")).toString();
        info.serverName = obj.value(QStringLiteral("ServerName")).toString();
        info.version = obj.value(QStringLiteral("Version")).toString();
        info.localAddress = obj.value(QStringLiteral("LocalAddress")).toString();
        info.startupWizardCompleted = obj.value(QStringLiteral("StartupWizardCompleted")).toBool(true);
        return info;
    }
};

struct DiscoveredServer {
    QString id;
    QString name;
    QString address;
    QString endpointAddress;

    static DiscoveredServer fromJson(const QJsonObject &obj)
    {
        DiscoveredServer server;
        server.id = obj.value(QStringLiteral("Id")).toString();
        server.name = obj.value(QStringLiteral("Name")).toString();
        server.address = obj.value(QStringLiteral("Address")).toString();
        server.endpointAddress = obj.value(QStringLiteral("EndpointAddress")).toString();
        return server;
    }
};

struct UserProfile {
    QString id;
    QString name;
    QString serverId;
    QString primaryImageTag;
    bool hasPassword = true;

    static UserProfile fromJson(const QJsonObject &obj)
    {
        UserProfile user;
        user.id = obj.value(QStringLiteral("Id")).toString();
        user.name = obj.value(QStringLiteral("Name")).toString();
        user.serverId = obj.value(QStringLiteral("ServerId")).toString();
        user.primaryImageTag = obj.value(QStringLiteral("PrimaryImageTag")).toString();
        user.hasPassword = obj.value(QStringLiteral("HasPassword")).toBool(true);
        return user;
    }
};

struct AuthResult {
    QString accessToken;
    QString serverId;
    UserProfile user;

    static AuthResult fromJson(const QJsonObject &obj)
    {
        AuthResult result;
        result.accessToken = obj.value(QStringLiteral("AccessToken")).toString();
        result.serverId = obj.value(QStringLiteral("ServerId")).toString();
        result.user = UserProfile::fromJson(obj.value(QStringLiteral("User")).toObject());
        return result;
    }
};

struct QuickConnectState {
    QString secret;
    QString code;
    bool authenticated = false;

    static QuickConnectState fromJson(const QJsonObject &obj)
    {
        QuickConnectState state;
        state.secret = obj.value(QStringLiteral("Secret")).toString();
        state.code = obj.value(QStringLiteral("Code")).toString();
        state.authenticated = obj.value(QStringLiteral("Authenticated")).toBool(false);
        return state;
    }
};

struct LibraryView {
    QString id;
    QString name;
    QString collectionType;
    QString primaryImageTag;

    static LibraryView fromJson(const QJsonObject &obj)
    {
        LibraryView view;
        view.id = obj.value(QStringLiteral("Id")).toString();
        view.name = obj.value(QStringLiteral("Name")).toString();
        view.collectionType = obj.value(QStringLiteral("CollectionType")).toString();
        const QJsonObject imageTags = obj.value(QStringLiteral("ImageTags")).toObject();
        view.primaryImageTag = imageTags.value(QStringLiteral("Primary")).toString();
        return view;
    }
};

struct PersonInfo {
    QString id;
    QString name;
    QString role;
    QString type;
    QString primaryImageTag;

    static PersonInfo fromJson(const QJsonObject &obj)
    {
        PersonInfo p;
        p.id = obj.value(QStringLiteral("Id")).toString();
        p.name = obj.value(QStringLiteral("Name")).toString();
        p.role = obj.value(QStringLiteral("Role")).toString();
        p.type = obj.value(QStringLiteral("Type")).toString();
        p.primaryImageTag = obj.value(QStringLiteral("PrimaryImageTag")).toString();
        return p;
    }
};

struct ChapterInfo {
    QString name;
    JellyfinTicks startPositionTicks{};
    QString imageTag;

    static ChapterInfo fromJson(const QJsonObject &obj)
    {
        ChapterInfo ch;
        ch.name = obj.value(QStringLiteral("Name")).toString();
        ch.startPositionTicks = JellyfinTicks{obj.value(QStringLiteral("StartPositionTicks")).toInteger(0)};
        ch.imageTag = obj.value(QStringLiteral("ImageTag")).toString();
        return ch;
    }
};

struct MediaStreamSummary {
    int index = -1;
    QString type;
    QString codec;
    QString language;
    QString title;
    QString displayTitle;
    int width = 0;
    int height = 0;
    int channels = 0;
    bool isDefault = false;
    bool isForced = false;
    bool isExternal = false;
    bool isTextSubtitleStream = false;
    QString deliveryMethod;
    QString deliveryUrl;

    static MediaStreamSummary fromJson(const QJsonObject &obj)
    {
        MediaStreamSummary stream;
        stream.index = obj.value(QStringLiteral("Index")).toInt(-1);
        stream.type = obj.value(QStringLiteral("Type")).toString();
        stream.codec = obj.value(QStringLiteral("Codec")).toString();
        stream.language = obj.value(QStringLiteral("Language")).toString();
        stream.title = obj.value(QStringLiteral("Title")).toString();
        stream.displayTitle = obj.value(QStringLiteral("DisplayTitle")).toString();
        stream.width = obj.value(QStringLiteral("Width")).toInt(0);
        stream.height = obj.value(QStringLiteral("Height")).toInt(0);
        stream.channels = obj.value(QStringLiteral("Channels")).toInt(0);
        stream.isDefault = obj.value(QStringLiteral("IsDefault")).toBool(false);
        stream.isForced = obj.value(QStringLiteral("IsForced")).toBool(false);
        stream.isExternal = obj.value(QStringLiteral("IsExternal")).toBool(false);
        stream.isTextSubtitleStream = obj.value(QStringLiteral("IsTextSubtitleStream")).toBool(false);
        stream.deliveryMethod = obj.value(QStringLiteral("DeliveryMethod")).toString();
        stream.deliveryUrl = obj.value(QStringLiteral("DeliveryUrl")).toString();
        return stream;
    }
};

struct MediaSourceInfo {
    QString id;
    QString name;
    QString container;
    QString eTag;
    QString transcodingUrl;
    QString transcodingSubProtocol;
    bool supportsDirectPlay = false;
    bool supportsDirectStream = false;
    bool supportsTranscoding = false;
    JellyfinTicks runTimeTicks{};
    int bitrate = 0;
    std::optional<int> defaultAudioStreamIndex;
    std::optional<int> defaultSubtitleStreamIndex;
    QVector<MediaStreamSummary> mediaStreams;

    static MediaSourceInfo fromJson(const QJsonObject &obj)
    {
        MediaSourceInfo src;
        src.id = obj.value(QStringLiteral("Id")).toString();
        src.name = obj.value(QStringLiteral("Name")).toString();
        src.container = obj.value(QStringLiteral("Container")).toString();
        src.eTag = obj.value(QStringLiteral("ETag")).toString();
        src.transcodingUrl = obj.value(QStringLiteral("TranscodingUrl")).toString();
        src.transcodingSubProtocol = obj.value(QStringLiteral("TranscodingSubProtocol")).toString();
        src.supportsDirectPlay = obj.value(QStringLiteral("SupportsDirectPlay")).toBool(false);
        src.supportsDirectStream = obj.value(QStringLiteral("SupportsDirectStream")).toBool(false);
        src.supportsTranscoding = obj.value(QStringLiteral("SupportsTranscoding")).toBool(false);
        src.runTimeTicks = JellyfinTicks{obj.value(QStringLiteral("RunTimeTicks")).toInteger(0)};
        src.bitrate = obj.value(QStringLiteral("Bitrate")).toInt(0);

        if (obj.contains(QStringLiteral("DefaultAudioStreamIndex"))
            && !obj.value(QStringLiteral("DefaultAudioStreamIndex")).isNull()) {
            src.defaultAudioStreamIndex = obj.value(QStringLiteral("DefaultAudioStreamIndex")).toInt();
        }
        if (obj.contains(QStringLiteral("DefaultSubtitleStreamIndex"))
            && !obj.value(QStringLiteral("DefaultSubtitleStreamIndex")).isNull()) {
            src.defaultSubtitleStreamIndex = obj.value(QStringLiteral("DefaultSubtitleStreamIndex")).toInt();
        }

        const QJsonArray streams = obj.value(QStringLiteral("MediaStreams")).toArray();
        src.mediaStreams.reserve(streams.size());
        for (const auto &s : streams) {
            if (s.isObject()) {
                src.mediaStreams.push_back(MediaStreamSummary::fromJson(s.toObject()));
            }
        }
        return src;
    }
};

struct PlaybackInfoResponse {
    QString playSessionId;
    QVector<MediaSourceInfo> mediaSources;

    static PlaybackInfoResponse fromJson(const QJsonObject &obj)
    {
        PlaybackInfoResponse resp;
        resp.playSessionId = obj.value(QStringLiteral("PlaySessionId")).toString();
        const QJsonArray arr = obj.value(QStringLiteral("MediaSources")).toArray();
        resp.mediaSources.reserve(arr.size());
        for (const auto &entry : arr) {
            if (entry.isObject()) {
                resp.mediaSources.push_back(MediaSourceInfo::fromJson(entry.toObject()));
            }
        }
        return resp;
    }
};

struct PlaybackReportInfo {
    QString itemId;
    QString mediaSourceId;
    QString playSessionId;
    QString playMethod = QStringLiteral("DirectPlay");
    JellyfinTicks positionTicks{};
    bool isPaused = false;
    bool isMuted = false;
    int volumeLevel = 100;
    std::optional<int> audioStreamIndex;
    std::optional<int> subtitleStreamIndex;
    bool canSeek = true;
    QString eventName;

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("ItemId"), itemId);
        if (!mediaSourceId.isEmpty()) {
            obj.insert(QStringLiteral("MediaSourceId"), mediaSourceId);
        }
        if (!playSessionId.isEmpty()) {
            obj.insert(QStringLiteral("PlaySessionId"), playSessionId);
        }
        obj.insert(QStringLiteral("PlayMethod"), playMethod);
        obj.insert(QStringLiteral("PositionTicks"), static_cast<qint64>(positionTicks.value));
        obj.insert(QStringLiteral("IsPaused"), isPaused);
        obj.insert(QStringLiteral("IsMuted"), isMuted);
        obj.insert(QStringLiteral("VolumeLevel"), volumeLevel);
        if (audioStreamIndex.has_value()) {
            obj.insert(QStringLiteral("AudioStreamIndex"), *audioStreamIndex);
        }
        if (subtitleStreamIndex.has_value()) {
            obj.insert(QStringLiteral("SubtitleStreamIndex"), *subtitleStreamIndex);
        }
        obj.insert(QStringLiteral("CanSeek"), canSeek);
        if (!eventName.isEmpty()) {
            obj.insert(QStringLiteral("EventName"), eventName);
        }
        return obj;
    }
};

struct MediaItem {
    QString id;
    QString name;
    QString type;
    QString seriesName;
    QString seriesId;
    QString seasonName;
    QString overview;
    QString officialRating;
    QString displayOrder;
    QStringList genres;
    QStringList studios;
    QStringList taglines;
    QVector<PersonInfo> people;
    QVector<ChapterInfo> chapters;
    QVector<MediaStreamSummary> mediaStreams;

    int productionYear = 0;
    int indexNumber = 0;
    int parentIndexNumber = 0;
    double communityRating = 0.0;
    double primaryImageAspectRatio = 0.0;
    JellyfinTicks runTimeTicks{};
    JellyfinTicks playbackPositionTicks{};
    bool played = false;
    bool isFavorite = false;
    int unplayedItemCount = 0;
    int childCount = 0;

    QString primaryImageTag;
    QString thumbImageTag;
    QString backdropImageTag;
    QString seriesPrimaryImageTag;
    QString parentThumbItemId;
    QString parentThumbImageTag;
    QString parentBackdropItemId;
    QString parentBackdropImageTag;

    double progressFraction() const noexcept
    {
        if (runTimeTicks.value <= 0 || playbackPositionTicks.value <= 0) {
            return 0.0;
        }
        const double fraction = static_cast<double>(playbackPositionTicks.value)
                              / static_cast<double>(runTimeTicks.value);
        return std::clamp(fraction, 0.0, 1.0);
    }

    static MediaItem fromJson(const QJsonObject &obj)
    {
        MediaItem item;
        item.id = obj.value(QStringLiteral("Id")).toString();
        item.name = obj.value(QStringLiteral("Name")).toString();
        item.type = obj.value(QStringLiteral("Type")).toString();
        item.seriesName = obj.value(QStringLiteral("SeriesName")).toString();
        item.seriesId = obj.value(QStringLiteral("SeriesId")).toString();
        item.seasonName = obj.value(QStringLiteral("SeasonName")).toString();
        item.overview = obj.value(QStringLiteral("Overview")).toString();
        item.officialRating = obj.value(QStringLiteral("OfficialRating")).toString();
        item.displayOrder = obj.value(QStringLiteral("DisplayOrder")).toString();

        for (const auto &g : obj.value(QStringLiteral("Genres")).toArray()) {
            const QString s = g.toString();
            if (!s.isEmpty()) {
                item.genres.push_back(s);
            }
        }
        for (const auto &st : obj.value(QStringLiteral("Studios")).toArray()) {
            const QString s = st.toObject().value(QStringLiteral("Name")).toString();
            if (!s.isEmpty()) {
                item.studios.push_back(s);
            }
        }
        for (const auto &t : obj.value(QStringLiteral("Taglines")).toArray()) {
            const QString s = t.toString();
            if (!s.isEmpty()) {
                item.taglines.push_back(s);
            }
        }
        for (const auto &p : obj.value(QStringLiteral("People")).toArray()) {
            if (p.isObject()) {
                item.people.push_back(PersonInfo::fromJson(p.toObject()));
            }
        }
        for (const auto &ch : obj.value(QStringLiteral("Chapters")).toArray()) {
            if (ch.isObject()) {
                item.chapters.push_back(ChapterInfo::fromJson(ch.toObject()));
            }
        }

        QJsonArray streamArray;
        const QJsonArray mediaSources = obj.value(QStringLiteral("MediaSources")).toArray();
        if (!mediaSources.isEmpty() && mediaSources.first().isObject()) {
            streamArray = mediaSources.first().toObject().value(QStringLiteral("MediaStreams")).toArray();
        }
        if (streamArray.isEmpty()) {
            streamArray = obj.value(QStringLiteral("MediaStreams")).toArray();
        }
        for (const auto &s : streamArray) {
            if (s.isObject()) {
                item.mediaStreams.push_back(MediaStreamSummary::fromJson(s.toObject()));
            }
        }

        item.productionYear = obj.value(QStringLiteral("ProductionYear")).toInt(0);
        item.indexNumber = obj.value(QStringLiteral("IndexNumber")).toInt(0);
        item.parentIndexNumber = obj.value(QStringLiteral("ParentIndexNumber")).toInt(0);
        item.communityRating = obj.value(QStringLiteral("CommunityRating")).toDouble(0.0);
        item.primaryImageAspectRatio = obj.value(QStringLiteral("PrimaryImageAspectRatio")).toDouble(0.0);
        item.runTimeTicks = JellyfinTicks{obj.value(QStringLiteral("RunTimeTicks")).toInteger(0)};

        const QJsonObject userData = obj.value(QStringLiteral("UserData")).toObject();
        item.playbackPositionTicks = JellyfinTicks{userData.value(QStringLiteral("PlaybackPositionTicks")).toInteger(0)};
        item.played = userData.value(QStringLiteral("Played")).toBool(false);
        item.isFavorite = userData.value(QStringLiteral("IsFavorite")).toBool(false);
        item.unplayedItemCount = userData.value(QStringLiteral("UnplayedItemCount")).toInt(0);
        item.childCount = obj.value(QStringLiteral("ChildCount")).toInt(0);

        const QJsonObject imageTags = obj.value(QStringLiteral("ImageTags")).toObject();
        item.primaryImageTag = imageTags.value(QStringLiteral("Primary")).toString();
        item.thumbImageTag = imageTags.value(QStringLiteral("Thumb")).toString();

        const QJsonArray backdropTags = obj.value(QStringLiteral("BackdropImageTags")).toArray();
        if (!backdropTags.isEmpty()) {
            item.backdropImageTag = backdropTags.first().toString();
        }

        item.seriesPrimaryImageTag = obj.value(QStringLiteral("SeriesPrimaryImageTag")).toString();
        item.parentThumbItemId = obj.value(QStringLiteral("ParentThumbItemId")).toString();
        item.parentThumbImageTag = obj.value(QStringLiteral("ParentThumbImageTag")).toString();
        item.parentBackdropItemId = obj.value(QStringLiteral("ParentBackdropItemId")).toString();

        const QJsonArray parentBackdropTags = obj.value(QStringLiteral("ParentBackdropImageTags")).toArray();
        if (!parentBackdropTags.isEmpty()) {
            item.parentBackdropImageTag = parentBackdropTags.first().toString();
        }

        return item;
    }
};

struct PagedItems {
    QVector<MediaItem> items;
    int totalRecordCount = 0;
    int startIndex = 0;

    static PagedItems fromJson(const QJsonObject &obj)
    {
        PagedItems page;
        page.totalRecordCount = obj.value(QStringLiteral("TotalRecordCount")).toInt(0);
        page.startIndex = obj.value(QStringLiteral("StartIndex")).toInt(0);
        const QJsonArray arr = obj.value(QStringLiteral("Items")).toArray();
        page.items.reserve(arr.size());
        for (const auto &entry : arr) {
            if (entry.isObject()) {
                page.items.push_back(MediaItem::fromJson(entry.toObject()));
            }
        }
        return page;
    }
};

struct ItemQueryOptions {
    QString parentId;
    QStringList includeItemTypes;
    QString sortBy = QStringLiteral("SortName");
    QString sortOrder = QStringLiteral("Ascending");
    QString searchTerm;
    QStringList filters;
    int startIndex = 0;
    int limit = 60;
    bool recursive = true;
    QStringList fields = {
        QStringLiteral("PrimaryImageAspectRatio"),
        QStringLiteral("Overview"),
        QStringLiteral("ProductionYear"),
        QStringLiteral("CommunityRating"),
        QStringLiteral("OfficialRating"),
        QStringLiteral("ChildCount"),
    };
};

} // namespace jellyfinqt::core::jellyfin
