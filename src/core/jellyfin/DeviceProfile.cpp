#include "core/jellyfin/DeviceProfile.hpp"

#include <QJsonArray>

namespace jellyfinqt::core::jellyfin {

namespace {

QJsonObject makeSubtitleProfile(const QString &format, const QString &method)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("Format"), format);
    obj.insert(QStringLiteral("Method"), method);
    return obj;
}

} // namespace

QJsonObject buildMpvDeviceProfile(int maxStreamingBitrate)
{
    QJsonObject directPlayVideo;
    directPlayVideo.insert(QStringLiteral("Type"), QStringLiteral("Video"));
    directPlayVideo.insert(QStringLiteral("Container"),
                           QStringLiteral("mkv,mp4,mov,m4v,webm,ts,m2ts,avi,flv"));
    directPlayVideo.insert(QStringLiteral("VideoCodec"),
                           QStringLiteral("h264,hevc,av1,vp9,vp8,mpeg4,mpeg2video,vc1"));
    directPlayVideo.insert(QStringLiteral("AudioCodec"),
                           QStringLiteral("aac,ac3,eac3,dts,dca,truehd,flac,opus,vorbis,mp3,pcm_s16le,pcm_s24le"));

    QJsonObject transcodeHls;
    transcodeHls.insert(QStringLiteral("Type"), QStringLiteral("Video"));
    transcodeHls.insert(QStringLiteral("Container"), QStringLiteral("ts"));
    transcodeHls.insert(QStringLiteral("Protocol"), QStringLiteral("hls"));
    transcodeHls.insert(QStringLiteral("VideoCodec"), QStringLiteral("h264,hevc"));
    transcodeHls.insert(QStringLiteral("AudioCodec"), QStringLiteral("aac,ac3,opus"));
    transcodeHls.insert(QStringLiteral("Context"), QStringLiteral("Streaming"));
    transcodeHls.insert(QStringLiteral("BreakOnNonKeyFrames"), true);
    transcodeHls.insert(QStringLiteral("MinSegments"), 1);

    QJsonArray subtitleProfiles;
    for (const auto &fmt : {QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
                            QStringLiteral("subrip"), QStringLiteral("pgssub"), QStringLiteral("dvdsub"),
                            QStringLiteral("dvbsub"), QStringLiteral("vtt"), QStringLiteral("mov_text"),
                            QStringLiteral("webvtt")}) {
        subtitleProfiles.append(makeSubtitleProfile(fmt, QStringLiteral("Embed")));
    }
    for (const auto &fmt : {QStringLiteral("srt"), QStringLiteral("ass"), QStringLiteral("ssa"),
                            QStringLiteral("vtt"), QStringLiteral("sub"), QStringLiteral("smi")}) {
        subtitleProfiles.append(makeSubtitleProfile(fmt, QStringLiteral("External")));
    }

    QJsonObject profile;
    profile.insert(QStringLiteral("Name"), QStringLiteral("JellyfinQt libmpv"));
    profile.insert(QStringLiteral("MaxStreamingBitrate"), maxStreamingBitrate);
    profile.insert(QStringLiteral("MaxStaticBitrate"), maxStreamingBitrate);
    profile.insert(QStringLiteral("DirectPlayProfiles"), QJsonArray{directPlayVideo});
    profile.insert(QStringLiteral("TranscodingProfiles"), QJsonArray{transcodeHls});
    profile.insert(QStringLiteral("ContainerProfiles"), QJsonArray{});
    profile.insert(QStringLiteral("CodecProfiles"), QJsonArray{});
    profile.insert(QStringLiteral("SubtitleProfiles"), subtitleProfiles);
    return profile;
}

} // namespace jellyfinqt::core::jellyfin
