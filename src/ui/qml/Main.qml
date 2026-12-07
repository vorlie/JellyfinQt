pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami
import JellyfinQt.UI

Controls.ApplicationWindow {
    id: root

    width: 1240
    height: 800
    minimumWidth: 860
    minimumHeight: 560
    visible: true
    title: AppViewModel.playerActive && AppViewModel.player.title.length > 0
        ? qsTr("JellyfinQt — %1").arg(AppViewModel.player.title)
        : (AppViewModel.serverName.length > 0
            ? qsTr("JellyfinQt — %1").arg(AppViewModel.serverName)
            : qsTr("JellyfinQt"))

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    color: Kirigami.Theme.backgroundColor

    Loader {
        anchors.fill: parent
        sourceComponent: {
            if (!AppViewModel.authenticated) {
                return connectComponent
            }
            if (AppViewModel.playerActive) {
                return playerComponent
            }
            return shellComponent
        }
    }

    Component {
        id: connectComponent
        ConnectPage {}
    }

    Component {
        id: shellComponent
        AppShellPage {}
    }

    Component {
        id: playerComponent
        PlayerPage {
            vm: AppViewModel.player
        }
    }
}
