#pragma once

#include <QString>

#include <functional>
#include <optional>

namespace jellyfinqt::core::session {

class ICredentialStore {
public:
    virtual ~ICredentialStore() = default;

    virtual void writeToken(const QString &key,
                            const QString &token,
                            std::function<void(bool ok, const QString &error)> cb) = 0;

    virtual void readToken(const QString &key,
                           std::function<void(std::optional<QString> token, const QString &error)> cb) = 0;

    virtual void deleteToken(const QString &key,
                             std::function<void(bool ok, const QString &error)> cb) = 0;
};

} // namespace jellyfinqt::core::session
