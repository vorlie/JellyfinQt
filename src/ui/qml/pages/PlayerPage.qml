pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Window
import org.kde.kirigami as Kirigami
import JellyfinQt.Player
import JellyfinQt.UI
import "../components"

Item {
    id: root

    required property PlayerViewModel vm
    property bool osdActive: true

    function wakeOsd() {
        osdActive = true
        if (!vm.paused && !osd.menuOpen) {
            hideTimer.restart()
        } else {
            hideTimer.stop()
        }
    }

    function toggleFullscreen() {
        const win = Window.window
        if (!win) {
            return
        }
        win.visibility = (win.visibility === Window.FullScreen)
            ? Window.Windowed
            : Window.FullScreen
    }

    Component.onCompleted: {
        forceActiveFocus()
        wakeOsd()
    }

    Component.onDestruction: {
        const win = Window.window
        if (win && win.visibility === Window.FullScreen) {
            win.visibility = Window.Windowed
        }
    }

    Timer {
        id: hideTimer
        interval: 3000
        repeat: false
        onTriggered: {
            if (!root.vm.paused && !osd.menuOpen) {
                root.osdActive = false
            }
        }
    }

    Connections {
        target: root.vm
        function onStateChanged() {
            root.wakeOsd()
        }
    }

    focus: true
    Keys.onPressed: function(event) {
        root.wakeOsd()
        if (event.key === Qt.Key_Space || event.key === Qt.Key_K) {
            root.vm.togglePause()
            event.accepted = true
        } else if (event.key === Qt.Key_Left) {
            root.vm.seekRelative(-10)
            event.accepted = true
        } else if (event.key === Qt.Key_Right) {
            root.vm.seekRelative(10)
            event.accepted = true
        } else if (event.key === Qt.Key_Up) {
            root.vm.setVolume(Math.min(100, root.vm.volume + 5))
            event.accepted = true
        } else if (event.key === Qt.Key_Down) {
            root.vm.setVolume(Math.max(0, root.vm.volume - 5))
            event.accepted = true
        } else if (event.key === Qt.Key_M) {
            root.vm.toggleMute()
            event.accepted = true
        } else if (event.key === Qt.Key_F) {
            root.toggleFullscreen()
            event.accepted = true
        } else if (event.key === Qt.Key_PageUp) {
            root.vm.nextChapter()
            event.accepted = true
        } else if (event.key === Qt.Key_PageDown) {
            root.vm.previousChapter()
            event.accepted = true
        } else if (event.key === Qt.Key_N && (event.modifiers & Qt.ShiftModifier)) {
            if (root.vm.hasNextEpisode) {
                root.vm.playNextEpisode()
            }
            event.accepted = true
        } else if (event.key === Qt.Key_P && (event.modifiers & Qt.ShiftModifier)) {
            if (root.vm.hasPreviousEpisode) {
                root.vm.playPreviousEpisode()
            }
            event.accepted = true
        } else if (event.key === Qt.Key_Escape) {
            const win = Window.window
            if (win && win.visibility === Window.FullScreen) {
                win.visibility = Window.Windowed
            } else {
                root.vm.stopAndClose()
            }
            event.accepted = true
        }
    }

    // Black optical video canvas behind MpvVideoItem
    Rectangle {
        anchors.fill: parent
        color: "#000000"
    }

    MpvVideoItem {
        id: videoSurface
        anchors.fill: parent
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton
        cursorShape: root.osdActive ? Qt.ArrowCursor : Qt.BlankCursor
        onPositionChanged: root.wakeOsd()
        onClicked: root.wakeOsd()
        onDoubleClicked: root.toggleFullscreen()
    }

    Controls.BusyIndicator {
        anchors.centerIn: parent
        running: root.vm.buffering
        visible: root.vm.buffering
    }

    Kirigami.InlineMessage {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Kirigami.Units.largeSpacing * 3
        type: Kirigami.MessageType.Error
        text: root.vm.errorMessage
        visible: root.vm.errorMessage.length > 0
        z: 3
    }

    PlayerOsd {
        id: osd
        anchors.fill: parent
        z: 2
        vm: root.vm
        isFullscreen: Window.window ? Window.window.visibility === Window.FullScreen : false
        osdVisible: root.osdActive || root.vm.paused || osd.menuOpen
        onToggleFullscreen: root.toggleFullscreen()
        onUserInteracted: root.wakeOsd()
    }
}
