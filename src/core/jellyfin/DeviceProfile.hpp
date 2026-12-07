#pragma once

#include <QJsonObject>

namespace jellyfinqt::core::jellyfin {

QJsonObject buildMpvDeviceProfile(int maxStreamingBitrate = 120'000'000);

} // namespace jellyfinqt::core::jellyfin
