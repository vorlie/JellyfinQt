#include "backend/keychain/QtKeychainStore.hpp"
#include "backend/mpv/MpvBackend.hpp"
#include "backend/mpv/MpvVideoItem.hpp"
#include "core/cache/ImageCache.hpp"
#include "core/cache/MetadataCache.hpp"
#include "core/config/AppConfig.hpp"
#include "core/jellyfin/DiscoveryClient.hpp"
#include "core/jellyfin/JellyfinClient.hpp"
#include "core/playback/PlaybackController.hpp"
#include "core/session/SessionManager.hpp"
#include "platform/linux/DiscordRpcService.hpp"
#include "platform/linux/MprisService.hpp"
#include "platform/linux/WaylandIdleInhibitor.hpp"
#include "ui/models/AppViewModel.hpp"
#include "ui/models/ArtworkImageProvider.hpp"
#include "ui/models/DetailViewModel.hpp"
#include "ui/models/HomeViewModel.hpp"
#include "ui/models/LibraryViewModel.hpp"
#include "ui/models/PlayerViewModel.hpp"
#include "ui/models/SearchViewModel.hpp"
#include "ui/models/SettingsViewModel.hpp"

#include <KIconTheme>
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QWindow>

#include <clocale>

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) {
        KIconTheme::initTheme();
    }

    // OpenGL RHI backend is required for libmpv's render_gl FBO sharing.
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

    QApplication app(argc, argv);

    // libmpv requires LC_NUMERIC="C" after QApplication locale initialization.
    std::setlocale(LC_NUMERIC, "C");

    QCoreApplication::setOrganizationName(QStringLiteral("JellyfinQt"));
    QCoreApplication::setApplicationName(QStringLiteral("JellyfinQt"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.1.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("org.jellyfinqt.JellyfinQt"));
    app.setWindowIcon(QIcon::fromTheme(
        QStringLiteral("org.jellyfinqt.JellyfinQt"),
        QIcon::fromTheme(QStringLiteral("video-television"))));

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")
        && (QQuickStyle::name().isEmpty() || QQuickStyle::name() == QLatin1String("Basic"))) {
        if (!qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) {
            QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
        } else {
            QQuickStyle::setStyle(QStringLiteral("Fusion"));
        }
    }

    jellyfinqt::core::config::AppConfig config;
    config.load();
    config.save();

    jellyfinqt::core::cache::ImageCache imageCache;
    jellyfinqt::core::cache::MetadataCache metadataCache;
    metadataCache.open();

    jellyfinqt::core::jellyfin::JellyfinClient client;
    jellyfinqt::core::jellyfin::DiscoveryClient discovery;
    jellyfinqt::backend::keychain::QtKeychainStore keychain;
    jellyfinqt::core::session::SessionManager sessionManager(config, client, discovery, keychain);

    // Declared before QQmlApplicationEngine so QQuickFramebufferObject/render_context
    // tears down before ~MpvBackend() destroys mpv_handle.
    jellyfinqt::backend::mpv::MpvBackend mpvBackend;
    mpvBackend.setHardwareDecodingEnabled(config.hardwareDecodingEnabled());
    jellyfinqt::backend::mpv::MpvVideoItem::setBackend(&mpvBackend);

    jellyfinqt::core::playback::PlaybackController playbackController(client, mpvBackend, &metadataCache);
    playbackController.setMaxStreamingBitrate(config.maxStreamingBitrate());

    jellyfinqt::platform::linux_desktop::MprisService mprisService(playbackController);
    mprisService.registerOnSessionBus();

    jellyfinqt::platform::linux_desktop::DiscordRpcService discordRpc(playbackController, &client, &metadataCache);
    discordRpc.setClientId(config.discordClientId());
    discordRpc.setImgurClientId(config.imgurClientId());
    discordRpc.setEnabled(config.discordRpcEnabled());

    jellyfinqt::platform::linux_desktop::WaylandIdleInhibitor idleInhibitor;

    jellyfinqt::ui::HomeViewModel homeViewModel(client, &metadataCache);
    jellyfinqt::ui::LibraryViewModel libraryViewModel(client);
    jellyfinqt::ui::DetailViewModel detailViewModel(client);
    jellyfinqt::ui::SearchViewModel searchViewModel(client);
    jellyfinqt::ui::PlayerViewModel playerViewModel(playbackController);
    jellyfinqt::ui::SettingsViewModel settingsViewModel(
        config,
        playbackController,
        imageCache,
        metadataCache,
        idleInhibitor.backendName(),
        mprisService.busName());

    jellyfinqt::ui::AppViewModel viewModel(sessionManager,
                                           homeViewModel,
                                           libraryViewModel,
                                           detailViewModel,
                                           searchViewModel,
                                           &playerViewModel,
                                           &settingsViewModel);
    jellyfinqt::ui::AppViewModel::setInstance(&viewModel);

    auto syncIdleInhibit = [&idleInhibitor, &playbackController, &config]() {
        const auto st = playbackController.state();
        const bool isPlaying = playbackController.isActive()
            && (st == jellyfinqt::core::playback::PlaybackState::Playing
                || st == jellyfinqt::core::playback::PlaybackState::Loading
                || st == jellyfinqt::core::playback::PlaybackState::Buffering);
        idleInhibitor.setInhibited(isPlaying && config.inhibitIdleDuringPlayback());
    };

    QObject::connect(&playbackController, &jellyfinqt::core::playback::PlaybackController::activeChanged,
                     &idleInhibitor, [syncIdleInhibit](bool) { syncIdleInhibit(); });
    QObject::connect(&playbackController, &jellyfinqt::core::playback::PlaybackController::stateChanged,
                     &idleInhibitor, [syncIdleInhibit](auto) { syncIdleInhibit(); });
    QObject::connect(&settingsViewModel, &jellyfinqt::ui::SettingsViewModel::inhibitIdleDuringPlaybackChanged,
                     &idleInhibitor, [syncIdleInhibit](bool) { syncIdleInhibit(); });

    settingsViewModel.setDiscordStatus(discordRpc.statusText());
    QObject::connect(&discordRpc, &jellyfinqt::platform::linux_desktop::DiscordRpcService::statusChanged,
                     &settingsViewModel, [&settingsViewModel, &discordRpc]() {
                         settingsViewModel.setDiscordStatus(discordRpc.statusText());
                     });
    QObject::connect(&settingsViewModel, &jellyfinqt::ui::SettingsViewModel::discordRpcSettingsChanged,
                     &discordRpc, [&discordRpc, &config]() {
                         discordRpc.setClientId(config.discordClientId());
                         discordRpc.setImgurClientId(config.imgurClientId());
                         discordRpc.setEnabled(config.discordRpcEnabled());
                     });

    QObject::connect(&detailViewModel, &jellyfinqt::ui::DetailViewModel::playRequested,
                     &playbackController, [&playbackController](const QString &itemId, qint64 startTicks) {
                         playbackController.playItem(itemId, jellyfinqt::core::jellyfin::JellyfinTicks{startTicks});
                     });

    QObject::connect(&playbackController, &jellyfinqt::core::playback::PlaybackController::playbackStopped,
                     &viewModel, [&viewModel, &detailViewModel](const QString &stoppedItemId) {
                         viewModel.home()->refresh();
                         if (viewModel.currentPage() == QLatin1String("detail")
                             && !detailViewModel.itemId().isEmpty()
                             && (detailViewModel.itemId() == stoppedItemId
                                 || detailViewModel.isSeries()
                                 || detailViewModel.isCollection())) {
                             detailViewModel.loadItem(detailViewModel.itemId());
                         }
                     });

    QObject::connect(&sessionManager, &jellyfinqt::core::session::SessionManager::stateChanged,
                     &client, [&client](jellyfinqt::core::session::SessionManager::State state) {
                         if (state == jellyfinqt::core::session::SessionManager::State::Authenticated) {
                             client.reportCapabilities([](auto) {});
                         }
                     });

    auto *imageProvider = new jellyfinqt::ui::ArtworkImageProvider(client, imageCache);
    QObject::connect(&sessionManager, &jellyfinqt::core::session::SessionManager::serverInfoChanged,
                     &app, [imageProvider, &sessionManager]() {
                         imageProvider->setServerId(sessionManager.serverInfo().id);
                     });

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("jellyfin"), imageProvider);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);

    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     &playbackController, [&playbackController, &mpvBackend, &idleInhibitor, &discordRpc]() {
                         idleInhibitor.setInhibited(false);
                         discordRpc.shutdown();
                         playbackController.stop();
                         mpvBackend.prepareForShutdown();
                     });

    engine.loadFromModule(QStringLiteral("JellyfinQt.UI"), QStringLiteral("Main"));

    if (!engine.rootObjects().isEmpty()) {
        if (auto *mainWindow = qobject_cast<QWindow *>(engine.rootObjects().first())) {
            idleInhibitor.setWindow(mainWindow);
            QObject::connect(&mprisService, &jellyfinqt::platform::linux_desktop::MprisService::raiseRequested,
                             mainWindow, [mainWindow]() {
                                 mainWindow->show();
                                 mainWindow->raise();
                                 mainWindow->requestActivate();
                             });
        }
    }

    QObject::connect(&mprisService, &jellyfinqt::platform::linux_desktop::MprisService::quitRequested,
                     &app, &QCoreApplication::quit);

    sessionManager.restoreSession();

    return app.exec();
}
