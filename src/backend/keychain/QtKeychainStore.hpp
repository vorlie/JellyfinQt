#pragma once

#include "core/session/ICredentialStore.hpp"

#include <QObject>
#include <QString>

namespace jellyfinqt::backend::keychain {

class QtKeychainStore final : public QObject, public core::session::ICredentialStore {
    Q_OBJECT

public:
    explicit QtKeychainStore(QString serviceName = QStringLiteral("org.jellyfinqt.JellyfinQt"),
                             QObject *parent = nullptr);

    void writeToken(const QString &key,
                    const QString &token,
                    std::function<void(bool ok, const QString &error)> cb) override;

    void readToken(const QString &key,
                   std::function<void(std::optional<QString> token, const QString &error)> cb) override;

    void deleteToken(const QString &key,
                     std::function<void(bool ok, const QString &error)> cb) override;

private:
    QString m_serviceName;
};

} // namespace jellyfinqt::backend::keychain
