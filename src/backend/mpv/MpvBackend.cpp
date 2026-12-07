#include "backend/mpv/MpvBackend.hpp"

#include <QByteArray>
#include <QMetaObject>
#include <QtGlobal>

#include <algorithm>
#include <cstring>
#include <vector>

namespace jellyfinqt::backend::mpv {

namespace {

enum PropId : uint64_t {
    PropTimePos = 1,
    PropDuration,
    PropPause,
    PropPausedForCache,
    PropCoreIdle,
    PropVolume,
    PropMute,
    PropAid,
    PropSid,
    PropTrackList,
    PropChapterList,
    PropHwdecCurrent,
};

QString nodeToString(const mpv_node &node)
{
    if (node.format == MPV_FORMAT_STRING && node.u.string) {
        return QString::fromUtf8(node.u.string);
    }
    return {};
}

} // namespace

MpvBackend::MpvBackend(QObject *parent)
    : IPlaybackBackend(parent)
{
    m_mpv = mpv_create();
    if (!m_mpv) {
        return;
    }

    mpv_set_option_string(m_mpv, "vo", "libmpv");
    mpv_set_option_string(m_mpv, "hwdec", "auto-safe");
    mpv_set_option_string(m_mpv, "ao", "pipewire,pulse,alsa");
    mpv_set_option_string(m_mpv, "audio-client-name", "JellyfinQt");
    mpv_set_option_string(m_mpv, "osc", "no");
    mpv_set_option_string(m_mpv, "osd-level", "0");
    mpv_set_option_string(m_mpv, "input-default-bindings", "no");
    mpv_set_option_string(m_mpv, "input-vo-keyboard", "no");
    mpv_set_option_string(m_mpv, "idle", "yes");
    mpv_set_option_string(m_mpv, "keep-open", "no");
    mpv_set_option_string(m_mpv, "terminal", "no");
    mpv_set_option_string(m_mpv, "sub-auto", "no");
    mpv_set_option_string(m_mpv, "embeddedfonts", "yes");
    mpv_set_option_string(m_mpv, "tone-mapping", "bt.2446a");
    mpv_set_option_string(m_mpv, "hdr-compute-peak", "yes");
    mpv_set_option_string(m_mpv, "gamut-mapping-mode", "perceptual");
    mpv_set_option_string(m_mpv, "video-timing-offset", "0");

    if (mpv_initialize(m_mpv) < 0) {
        mpv_destroy(m_mpv);
        m_mpv = nullptr;
        return;
    }

    mpv_observe_property(m_mpv, PropTimePos, "time-pos", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PropDuration, "duration", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PropPause, "pause", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PropPausedForCache, "paused-for-cache", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PropCoreIdle, "core-idle", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PropVolume, "volume", MPV_FORMAT_DOUBLE);
    mpv_observe_property(m_mpv, PropMute, "mute", MPV_FORMAT_FLAG);
    mpv_observe_property(m_mpv, PropAid, "aid", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, PropSid, "sid", MPV_FORMAT_INT64);
    mpv_observe_property(m_mpv, PropTrackList, "track-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, PropChapterList, "chapter-list", MPV_FORMAT_NODE);
    mpv_observe_property(m_mpv, PropHwdecCurrent, "hwdec-current", MPV_FORMAT_STRING);

    mpv_set_wakeup_callback(m_mpv, &MpvBackend::onWakeup, this);
}

MpvBackend::~MpvBackend()
{
    prepareForShutdown();
}

void MpvBackend::prepareForShutdown()
{
    if (!m_mpv || m_shuttingDown) {
        return;
    }
    m_shuttingDown = true;
    mpv_set_wakeup_callback(m_mpv, nullptr, nullptr);
    mpv_terminate_destroy(m_mpv);
    m_mpv = nullptr;
}

mpv_handle *MpvBackend::mpvHandle() const
{
    return m_mpv;
}

void MpvBackend::requestRenderUpdate()
{
    if (!m_shuttingDown) {
        emit renderUpdateRequested();
    }
}

void MpvBackend::onWakeup(void *ctx)
{
    auto *self = static_cast<MpvBackend *>(ctx);
    QMetaObject::invokeMethod(self, &MpvBackend::drainEvents, Qt::QueuedConnection);
}

void MpvBackend::load(const core::playback::MediaLoadRequest &request)
{
    if (!m_mpv || !request.url.isValid()) {
        emit errorOccurred(QStringLiteral("Playback backend is not initialized or URL is invalid."));
        return;
    }

    m_pendingRequest = request;
    m_hasPendingPostLoad = true;
    m_loadingFile = true;
    m_fileLoaded = false;
    m_paused = false;
    m_positionSeconds = request.startSeconds;
    m_durationSeconds = 0.0;
    m_tracks.clear();
    m_chapters.clear();
    emit tracksChanged();
    emit chaptersChanged();
    updateComputedState();

    // Set HTTP headers cleanly via mpv option array so tokens stay out of URLs.
    std::vector<QByteArray> headerUtf8;
    std::vector<mpv_node> headerNodes;
    headerUtf8.reserve(static_cast<size_t>(request.httpHeaders.size()));
    headerNodes.reserve(static_cast<size_t>(request.httpHeaders.size()));
    for (const QString &h : request.httpHeaders) {
        headerUtf8.push_back(h.toUtf8());
        mpv_node n{};
        n.format = MPV_FORMAT_STRING;
        n.u.string = headerUtf8.back().data();
        headerNodes.push_back(n);
    }
    mpv_node_list list{};
    list.num = static_cast<int>(headerNodes.size());
    list.values = headerNodes.data();
    mpv_node arrayNode{};
    arrayNode.format = MPV_FORMAT_NODE_ARRAY;
    arrayNode.u.list = &list;
    mpv_set_option(m_mpv, "http-header-fields", MPV_FORMAT_NODE, &arrayNode);

    const QByteArray startStr = request.startSeconds > 0.5
        ? QByteArray::number(request.startSeconds, 'f', 3)
        : QByteArrayLiteral("0");
    mpv_set_option_string(m_mpv, "start", startStr.constData());

    int unpauseFlag = 0;
    mpv_set_property(m_mpv, "pause", MPV_FORMAT_FLAG, &unpauseFlag);

    const QByteArray urlUtf8 = request.url.toString(QUrl::FullyEncoded).toUtf8();
    const char *cmd[] = {"loadfile", urlUtf8.constData(), "replace", nullptr};
    const int rc = mpv_command_async(m_mpv, 0, cmd);
    if (rc < 0) {
        m_loadingFile = false;
        updateComputedState();
        emit errorOccurred(QStringLiteral("mpv failed to start stream (%1).").arg(QString::fromUtf8(mpv_error_string(rc))));
    }
}

void MpvBackend::play()
{
    if (!m_mpv) {
        return;
    }
    int flag = 0;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvBackend::pause()
{
    if (!m_mpv) {
        return;
    }
    int flag = 1;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvBackend::togglePause()
{
    if (!m_mpv) {
        return;
    }
    int flag = m_paused ? 0 : 1;
    mpv_set_property_async(m_mpv, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvBackend::stop()
{
    if (!m_mpv) {
        return;
    }
    m_loadingFile = false;
    m_fileLoaded = false;
    m_hasPendingPostLoad = false;
    m_tracks.clear();
    m_chapters.clear();
    const char *cmd[] = {"stop", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
    emit tracksChanged();
    emit chaptersChanged();
    updateComputedState();
}

void MpvBackend::seekAbsolute(double seconds)
{
    if (!m_mpv) {
        return;
    }
    const QByteArray sec = QByteArray::number(qMax(0.0, seconds), 'f', 3);
    const char *cmd[] = {"seek", sec.constData(), "absolute", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvBackend::seekRelative(double deltaSeconds)
{
    if (!m_mpv) {
        return;
    }
    const QByteArray sec = QByteArray::number(deltaSeconds, 'f', 3);
    const char *cmd[] = {"seek", sec.constData(), "relative", nullptr};
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvBackend::setVolume(int volume)
{
    if (!m_mpv) {
        return;
    }
    double vol = static_cast<double>(std::clamp(volume, 0, 100));
    mpv_set_property_async(m_mpv, 0, "volume", MPV_FORMAT_DOUBLE, &vol);
}

void MpvBackend::setMuted(bool muted)
{
    if (!m_mpv) {
        return;
    }
    int flag = muted ? 1 : 0;
    mpv_set_property_async(m_mpv, 0, "mute", MPV_FORMAT_FLAG, &flag);
}

void MpvBackend::setAudioTrack(int mpvId)
{
    if (!m_mpv || mpvId <= 0) {
        return;
    }
    int64_t val = mpvId;
    mpv_set_property_async(m_mpv, 0, "aid", MPV_FORMAT_INT64, &val);
}

void MpvBackend::setSubtitleTrack(int mpvId)
{
    if (!m_mpv) {
        return;
    }
    if (mpvId <= 0) {
        mpv_set_property_string(m_mpv, "sid", "no");
        return;
    }
    int64_t val = mpvId;
    mpv_set_property_async(m_mpv, 0, "sid", MPV_FORMAT_INT64, &val);
}

void MpvBackend::addExternalSubtitle(const QUrl &url, const QString &title, const QString &language)
{
    if (!m_mpv || !url.isValid()) {
        return;
    }
    const QByteArray pathUtf8 = url.isLocalFile()
        ? url.toLocalFile().toUtf8()
        : url.toString(QUrl::FullyEncoded).toUtf8();
    const QByteArray titleUtf8 = title.toUtf8();
    const QByteArray langUtf8 = language.toUtf8();
    const char *cmd[] = {
        "sub-add",
        pathUtf8.constData(),
        "select",
        titleUtf8.isEmpty() ? nullptr : titleUtf8.constData(),
        (titleUtf8.isEmpty() || langUtf8.isEmpty()) ? nullptr : langUtf8.constData(),
        nullptr,
    };
    mpv_command_async(m_mpv, 0, cmd);
}

void MpvBackend::setHardwareDecodingEnabled(bool enabled)
{
    if (!m_mpv) {
        return;
    }
    mpv_set_property_string(m_mpv, "hwdec", enabled ? "auto-safe" : "no");
}

core::playback::PlaybackState MpvBackend::state() const
{
    return m_state;
}

double MpvBackend::positionSeconds() const
{
    return m_positionSeconds;
}

double MpvBackend::durationSeconds() const
{
    return m_durationSeconds;
}

int MpvBackend::volume() const
{
    return m_volume;
}

bool MpvBackend::isMuted() const
{
    return m_muted;
}

QVector<core::playback::PlaybackTrack> MpvBackend::tracks() const
{
    return m_tracks;
}

QVector<core::playback::PlaybackChapter> MpvBackend::chapters() const
{
    return m_chapters;
}

int MpvBackend::activeAudioTrack() const
{
    return m_activeAudioId;
}

int MpvBackend::activeSubtitleTrack() const
{
    return m_activeSubtitleId;
}

QString MpvBackend::hwdecActive() const
{
    return m_hwdecActive;
}

void MpvBackend::drainEvents()
{
    while (m_mpv && !m_shuttingDown) {
        mpv_event *ev = mpv_wait_event(m_mpv, 0.0);
        if (!ev || ev->event_id == MPV_EVENT_NONE) {
            break;
        }

        switch (ev->event_id) {
        case MPV_EVENT_START_FILE:
            m_loadingFile = true;
            updateComputedState();
            break;

        case MPV_EVENT_FILE_LOADED:
            m_loadingFile = false;
            m_fileLoaded = true;
            if (m_hasPendingPostLoad) {
                applyPendingLoadOptions();
                m_hasPendingPostLoad = false;
            }
            updateComputedState();
            break;

        case MPV_EVENT_END_FILE: {
            const auto *endInfo = static_cast<const mpv_event_end_file *>(ev->data);
            m_loadingFile = false;
            m_fileLoaded = false;
            if (endInfo && endInfo->reason == MPV_END_FILE_REASON_ERROR) {
                updateComputedState();
                emit errorOccurred(QStringLiteral("Playback failed (%1).")
                                       .arg(QString::fromUtf8(mpv_error_string(endInfo->error))));
                emit playbackEnded(false);
            } else if (endInfo && endInfo->reason == MPV_END_FILE_REASON_EOF) {
                updateComputedState();
                emit playbackEnded(true);
            } else {
                updateComputedState();
            }
            break;
        }

        case MPV_EVENT_PROPERTY_CHANGE:
            handlePropertyChange(static_cast<mpv_event_property *>(ev->data), ev->reply_userdata);
            break;

        case MPV_EVENT_SHUTDOWN:
            prepareForShutdown();
            return;

        default:
            break;
        }
    }
}

void MpvBackend::handlePropertyChange(mpv_event_property *prop, uint64_t userdata)
{
    if (!prop) {
        return;
    }

    switch (userdata) {
    case PropTimePos:
        if (prop->format == MPV_FORMAT_DOUBLE && prop->data) {
            m_positionSeconds = *static_cast<double *>(prop->data);
            emit positionChanged(m_positionSeconds);
        }
        break;

    case PropDuration:
        if (prop->format == MPV_FORMAT_DOUBLE && prop->data) {
            m_durationSeconds = *static_cast<double *>(prop->data);
            emit durationChanged(m_durationSeconds);
        }
        break;

    case PropPause:
        if (prop->format == MPV_FORMAT_FLAG && prop->data) {
            m_paused = (*static_cast<int *>(prop->data) != 0);
            updateComputedState();
        }
        break;

    case PropPausedForCache:
        if (prop->format == MPV_FORMAT_FLAG && prop->data) {
            m_pausedForCache = (*static_cast<int *>(prop->data) != 0);
            updateComputedState();
        }
        break;

    case PropCoreIdle:
        if (prop->format == MPV_FORMAT_FLAG && prop->data) {
            m_coreIdle = (*static_cast<int *>(prop->data) != 0);
            updateComputedState();
        }
        break;

    case PropVolume:
        if (prop->format == MPV_FORMAT_DOUBLE && prop->data) {
            const int newVol = qRound(*static_cast<double *>(prop->data));
            if (m_volume != newVol) {
                m_volume = newVol;
                emit volumeChanged(m_volume);
            }
        }
        break;

    case PropMute:
        if (prop->format == MPV_FORMAT_FLAG && prop->data) {
            const bool muted = (*static_cast<int *>(prop->data) != 0);
            if (m_muted != muted) {
                m_muted = muted;
                emit mutedChanged(m_muted);
            }
        }
        break;

    case PropAid:
        if (prop->format == MPV_FORMAT_INT64 && prop->data) {
            const int id = static_cast<int>(*static_cast<int64_t *>(prop->data));
            if (m_activeAudioId != id) {
                m_activeAudioId = id;
                emit activeAudioTrackChanged(m_activeAudioId);
            }
        } else if (prop->format == MPV_FORMAT_NONE) {
            m_activeAudioId = -1;
            emit activeAudioTrackChanged(-1);
        }
        break;

    case PropSid:
        if (prop->format == MPV_FORMAT_INT64 && prop->data) {
            const int id = static_cast<int>(*static_cast<int64_t *>(prop->data));
            if (m_activeSubtitleId != id) {
                m_activeSubtitleId = id;
                emit activeSubtitleTrackChanged(m_activeSubtitleId);
            }
        } else if (prop->format == MPV_FORMAT_NONE) {
            if (m_activeSubtitleId != -1) {
                m_activeSubtitleId = -1;
                emit activeSubtitleTrackChanged(-1);
            }
        }
        break;

    case PropTrackList:
        if (prop->format == MPV_FORMAT_NODE && prop->data) {
            parseTrackListNode(static_cast<const mpv_node *>(prop->data));
        }
        break;

    case PropChapterList:
        if (prop->format == MPV_FORMAT_NODE && prop->data) {
            parseChapterListNode(static_cast<const mpv_node *>(prop->data));
        }
        break;

    case PropHwdecCurrent:
        if (prop->format == MPV_FORMAT_STRING && prop->data) {
            const char *val = *static_cast<const char *const *>(prop->data);
            const QString hw = val ? QString::fromUtf8(val) : QString();
            if (m_hwdecActive != hw) {
                m_hwdecActive = hw;
                emit hwdecActiveChanged(m_hwdecActive);
            }
        }
        break;

    default:
        break;
    }
}

void MpvBackend::parseTrackListNode(const mpv_node *node)
{
    if (!node || node->format != MPV_FORMAT_NODE_ARRAY || !node->u.list) {
        return;
    }

    QVector<core::playback::PlaybackTrack> parsed;
    const mpv_node_list *arr = node->u.list;
    for (int i = 0; i < arr->num; ++i) {
        const mpv_node &entry = arr->values[i];
        if (entry.format != MPV_FORMAT_NODE_MAP || !entry.u.list) {
            continue;
        }

        core::playback::PlaybackTrack track;
        const mpv_node_list *map = entry.u.list;
        for (int k = 0; k < map->num; ++k) {
            const char *key = map->keys[k];
            const mpv_node &val = map->values[k];
            if (!key) {
                continue;
            }
            if (std::strcmp(key, "id") == 0 && val.format == MPV_FORMAT_INT64) {
                track.mpvId = static_cast<int>(val.u.int64);
            } else if (std::strcmp(key, "type") == 0) {
                track.type = nodeToString(val);
            } else if (std::strcmp(key, "title") == 0) {
                track.title = nodeToString(val);
            } else if (std::strcmp(key, "lang") == 0) {
                track.language = nodeToString(val);
            } else if (std::strcmp(key, "codec") == 0) {
                track.codec = nodeToString(val);
            } else if (std::strcmp(key, "default") == 0 && val.format == MPV_FORMAT_FLAG) {
                track.isDefault = (val.u.flag != 0);
            } else if (std::strcmp(key, "external") == 0 && val.format == MPV_FORMAT_FLAG) {
                track.isExternal = (val.u.flag != 0);
            } else if (std::strcmp(key, "external-filename") == 0) {
                track.externalUrl = nodeToString(val);
            }
        }

        if (track.type == QLatin1String("audio") || track.type == QLatin1String("sub")) {
            parsed.push_back(std::move(track));
        }
    }

    m_tracks = std::move(parsed);
    emit tracksChanged();
}

void MpvBackend::parseChapterListNode(const mpv_node *node)
{
    if (!node || node->format != MPV_FORMAT_NODE_ARRAY || !node->u.list) {
        if (!m_chapters.isEmpty()) {
            m_chapters.clear();
            emit chaptersChanged();
        }
        return;
    }

    QVector<core::playback::PlaybackChapter> parsed;
    const mpv_node_list *arr = node->u.list;
    parsed.reserve(arr->num);
    for (int i = 0; i < arr->num; ++i) {
        const mpv_node &entry = arr->values[i];
        if (entry.format != MPV_FORMAT_NODE_MAP || !entry.u.list) {
            continue;
        }

        core::playback::PlaybackChapter ch;
        ch.index = static_cast<int>(parsed.size());
        const mpv_node_list *map = entry.u.list;
        for (int k = 0; k < map->num; ++k) {
            const char *key = map->keys[k];
            const mpv_node &val = map->values[k];
            if (!key) {
                continue;
            }
            if (std::strcmp(key, "title") == 0) {
                ch.title = nodeToString(val);
            } else if (std::strcmp(key, "time") == 0) {
                if (val.format == MPV_FORMAT_DOUBLE) {
                    ch.startSeconds = val.u.double_;
                } else if (val.format == MPV_FORMAT_INT64) {
                    ch.startSeconds = static_cast<double>(val.u.int64);
                }
            }
        }
        parsed.push_back(std::move(ch));
    }

    m_chapters = std::move(parsed);
    emit chaptersChanged();
}

void MpvBackend::applyPendingLoadOptions()
{
    if (!m_mpv) {
        return;
    }

    if (m_pendingRequest.initialAudioMpvId > 0) {
        setAudioTrack(m_pendingRequest.initialAudioMpvId);
    }
    if (m_pendingRequest.disableSubtitles) {
        setSubtitleTrack(-1);
    } else if (m_pendingRequest.initialSubtitleMpvId > 0) {
        setSubtitleTrack(m_pendingRequest.initialSubtitleMpvId);
    }

    for (const auto &extSub : m_pendingRequest.externalSubtitles) {
        if (extSub.externalUrl.isEmpty()) {
            continue;
        }
        const QByteArray urlUtf8 = extSub.externalUrl.toUtf8();
        const QByteArray titleUtf8 = extSub.title.toUtf8();
        const QByteArray langUtf8 = extSub.language.toUtf8();
        const char *flag = (!m_pendingRequest.disableSubtitles
                            && m_pendingRequest.initialSubtitleMpvId <= 0
                            && extSub.isDefault)
            ? "select"
            : "auto";
        const char *cmd[] = {
            "sub-add",
            urlUtf8.constData(),
            flag,
            titleUtf8.isEmpty() ? nullptr : titleUtf8.constData(),
            (titleUtf8.isEmpty() || langUtf8.isEmpty()) ? nullptr : langUtf8.constData(),
            nullptr,
        };
        mpv_command_async(m_mpv, 0, cmd);
    }
}

void MpvBackend::updateComputedState()
{
    core::playback::PlaybackState next = core::playback::PlaybackState::Idle;
    if (m_loadingFile) {
        next = core::playback::PlaybackState::Loading;
    } else if (!m_fileLoaded && m_coreIdle) {
        next = core::playback::PlaybackState::Idle;
    } else if (m_pausedForCache) {
        next = core::playback::PlaybackState::Buffering;
    } else if (m_paused) {
        next = core::playback::PlaybackState::Paused;
    } else {
        next = core::playback::PlaybackState::Playing;
    }

    if (m_state != next) {
        m_state = next;
        emit stateChanged(m_state);
    }
}

} // namespace jellyfinqt::backend::mpv
