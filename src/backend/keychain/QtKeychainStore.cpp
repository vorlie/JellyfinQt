#include "backend/keychain/QtKeychainStore.hpp"

#include <qt6keychain/keychain.h>

#include <utility>

namespace jellyfinqt::backend::keychain {

QtKeychainStore::QtKeychainStore(QString serviceName, QObject *parent)
    : QObject(parent)
    , m_serviceName(std::move(serviceName))
{
}

void QtKeychainStore::writeToken(const QString &key,
                                 const QString &token,
                                 std::function<void(bool, const QString &)> cb)
{
    auto *job = new QKeychain::WritePasswordJob(m_serviceName, this);
    job->setAutoDelete(true);
    job->setKey(key);
    job->setTextData(token);
    connect(job, &QKeychain::Job::finished, this, [cb = std::move(cb)](QKeychain::Job *finishedJob) {
        if (finishedJob->error() != QKeychain::NoError) {
            cb(false, finishedJob->errorString());
            return;
        }
        cb(true, {});
    });
    job->start();
}

void QtKeychainStore::readToken(const QString &key,
                                std::function<void(std::optional<QString>, const QString &)> cb)
{
    auto *job = new QKeychain::ReadPasswordJob(m_serviceName, this);
    job->setAutoDelete(true);
    job->setKey(key);
    connect(job, &QKeychain::Job::finished, this, [cb = std::move(cb)](QKeychain::Job *finishedJob) {
        auto *readJob = static_cast<QKeychain::ReadPasswordJob *>(finishedJob);
        if (readJob->error() == QKeychain::EntryNotFound) {
            cb(std::nullopt, {});
            return;
        }
        if (readJob->error() != QKeychain::NoError) {
            cb(std::nullopt, readJob->errorString());
            return;
        }
        cb(readJob->textData(), {});
    });
    job->start();
}

void QtKeychainStore::deleteToken(const QString &key,
                                  std::function<void(bool, const QString &)> cb)
{
    auto *job = new QKeychain::DeletePasswordJob(m_serviceName, this);
    job->setAutoDelete(true);
    job->setKey(key);
    connect(job, &QKeychain::Job::finished, this, [cb = std::move(cb)](QKeychain::Job *finishedJob) {
        if (finishedJob->error() == QKeychain::EntryNotFound) {
            cb(true, {});
            return;
        }
        if (finishedJob->error() != QKeychain::NoError) {
            cb(false, finishedJob->errorString());
            return;
        }
        cb(true, {});
    });
    job->start();
}

} // namespace jellyfinqt::backend::keychain
