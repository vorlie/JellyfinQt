pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI

Item {
    id: root

    required property PlayerViewModel vm
    required property bool isFullscreen
    property bool osdVisible: true
    readonly property bool menuOpen: audioMenu.opened || subtitleMenu.opened || chapterMenu.opened || subtitleDialog.visible

    signal toggleFullscreen()
    signal userInteracted()

    opacity: osdVisible ? 1.0 : 0.0
    visible: opacity > 0.01

    Behavior on opacity {
        NumberAnimation { duration: Kirigami.Units.shortDuration }
    }

    // Top bar scrim
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 112
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.78) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.0) }
        }
    }

    // Bottom bar scrim
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        height: 156
        gradient: Gradient {
            GradientStop { position: 0.0; color: Qt.rgba(0, 0, 0, 0.0) }
            GradientStop { position: 1.0; color: Qt.rgba(0, 0, 0, 0.85) }
        }
    }

    // Top bar
    RowLayout {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.mediumSpacing

        Kirigami.Theme.colorSet: Kirigami.Theme.Complementary

        Controls.Button {
            text: qsTr("Back")
            icon.name: "go-previous"
            onClicked: {
                root.userInteracted()
                root.vm.stopAndClose()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Kirigami.Heading {
                Layout.fillWidth: true
                text: root.vm.title
                level: 3
                elide: Text.ElideRight
            }

            Controls.Label {
                Layout.fillWidth: true
                text: {
                    if (root.vm.subtitle.length > 0 && root.vm.currentChapterTitle.length > 0) {
                        return root.vm.subtitle + " · " + root.vm.currentChapterTitle
                    }
                    return root.vm.subtitle.length > 0 ? root.vm.subtitle : root.vm.currentChapterTitle
                }
                visible: text.length > 0
                opacity: 0.8
                elide: Text.ElideRight
            }
        }

        Controls.Label {
            visible: root.vm.playMethod.length > 0
            text: root.vm.hwdecActive.length > 0
                ? qsTr("%1 · %2").arg(root.vm.playMethod, root.vm.hwdecActive.toUpperCase())
                : root.vm.playMethod
            opacity: 0.75
        }
    }

    // Bottom controls
    ColumnLayout {
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Theme.colorSet: Kirigami.Theme.Complementary

        // Seek bar
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.mediumSpacing

            Controls.Label {
                text: root.vm.positionText
                Layout.minimumWidth: 54
                horizontalAlignment: Text.AlignRight
            }

            Controls.Slider {
                id: seekSlider
                Layout.fillWidth: true
                from: 0
                to: Math.max(1.0, root.vm.durationSeconds)
                value: seekSlider.pressed ? seekSlider.value : root.vm.positionSeconds
                enabled: root.vm.durationSeconds > 0
                onPressedChanged: {
                    root.userInteracted()
                    if (!pressed) {
                        root.vm.seek(value)
                    }
                }

                Item {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: seekSlider.leftPadding + (seekSlider.handle ? seekSlider.handle.width / 2 : 0)
                    anchors.rightMargin: seekSlider.rightPadding + (seekSlider.handle ? seekSlider.handle.width / 2 : 0)
                    anchors.verticalCenter: parent.verticalCenter
                    height: 10
                    visible: root.vm.chapters.length > 0 && root.vm.durationSeconds > 0
                    enabled: false

                    Repeater {
                        model: root.vm.chapters

                        Rectangle {
                            id: chapterMarker
                            required property var modelData
                            readonly property real fraction: Math.min(1.0, Math.max(0.0,
                                modelData.startSeconds / Math.max(1.0, root.vm.durationSeconds)))
                            x: Math.round(fraction * parent.width) - 1
                            width: 2
                            height: parent.height
                            visible: chapterMarker.modelData.startSeconds > 0
                            color: Kirigami.Theme.textColor
                            opacity: 0.6
                        }
                    }
                }
            }

            Controls.Label {
                text: root.vm.durationText
                Layout.minimumWidth: 54
            }
        }

        // Transport + Track & Volume controls
        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Controls.Button {
                icon.name: "media-skip-backward"
                text: qsTr("Prev Ep")
                visible: root.vm.hasPreviousEpisode || root.vm.hasNextEpisode
                enabled: root.vm.hasPreviousEpisode
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: root.vm.previousEpisodeLabel.length > 0
                    ? qsTr("Previous Episode: %1 (Shift+P)").arg(root.vm.previousEpisodeLabel)
                    : qsTr("Previous Episode (Shift+P)")
                onClicked: {
                    root.userInteracted()
                    root.vm.playPreviousEpisode()
                }
            }

            Controls.Button {
                icon.name: "media-seek-backward"
                text: qsTr("-10s")
                onClicked: {
                    root.userInteracted()
                    root.vm.seekRelative(-10)
                }
            }

            Controls.Button {
                highlighted: true
                icon.name: root.vm.paused ? "media-playback-start" : "media-playback-pause"
                text: root.vm.paused ? qsTr("Play") : qsTr("Pause")
                onClicked: {
                    root.userInteracted()
                    root.vm.togglePause()
                }
            }

            Controls.Button {
                icon.name: "media-seek-forward"
                text: qsTr("+10s")
                onClicked: {
                    root.userInteracted()
                    root.vm.seekRelative(10)
                }
            }

            Controls.Button {
                icon.name: "media-skip-forward"
                text: qsTr("Next Ep")
                visible: root.vm.hasPreviousEpisode || root.vm.hasNextEpisode
                enabled: root.vm.hasNextEpisode
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: root.vm.nextEpisodeLabel.length > 0
                    ? qsTr("Next Episode: %1 (Shift+N)").arg(root.vm.nextEpisodeLabel)
                    : qsTr("Next Episode (Shift+N)")
                onClicked: {
                    root.userInteracted()
                    root.vm.playNextEpisode()
                }
            }

            Controls.Button {
                icon.name: "media-playback-stop"
                text: qsTr("Stop")
                onClicked: {
                    root.userInteracted()
                    root.vm.stopAndClose()
                }
            }

            Item { Layout.fillWidth: true }

            // Volume
            Controls.Button {
                flat: true
                icon.name: root.vm.muted || root.vm.volume === 0 ? "audio-volume-muted" : "audio-volume-high"
                onClicked: {
                    root.userInteracted()
                    root.vm.toggleMute()
                }
            }

            Controls.Slider {
                id: volumeSlider
                Layout.preferredWidth: 110
                from: 0
                to: 100
                stepSize: 1
                value: root.vm.volume
                onMoved: {
                    root.userInteracted()
                    root.vm.setVolume(Math.round(value))
                }
            }

            // Chapter controls & menu
            Controls.Button {
                flat: true
                icon.name: "go-previous"
                visible: root.vm.chapters.length > 0
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: qsTr("Previous Chapter (PageDown)")
                onClicked: {
                    root.userInteracted()
                    root.vm.previousChapter()
                }
            }

            Controls.Button {
                id: chapterButton
                text: qsTr("Chapters")
                icon.name: "view-list-details"
                visible: root.vm.chapters.length > 0
                onClicked: {
                    root.userInteracted()
                    chapterMenu.open()
                }

                Controls.Menu {
                    id: chapterMenu
                    y: -height

                    Repeater {
                        model: root.vm.chapters

                        Controls.MenuItem {
                            id: chapterItem
                            required property var modelData
                            text: chapterItem.modelData.label
                            checkable: true
                            checked: chapterItem.modelData.index === root.vm.currentChapterIndex
                            onTriggered: root.vm.seekToChapter(chapterItem.modelData.index)
                        }
                    }
                }
            }

            Controls.Button {
                flat: true
                icon.name: "go-next"
                visible: root.vm.chapters.length > 0
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: qsTr("Next Chapter (PageUp)")
                onClicked: {
                    root.userInteracted()
                    root.vm.nextChapter()
                }
            }

            // Audio tracks menu
            Controls.Button {
                id: audioButton
                text: qsTr("Audio")
                icon.name: "audio-x-generic"
                enabled: root.vm.audioTracks.length > 0
                onClicked: {
                    root.userInteracted()
                    audioMenu.open()
                }

                Controls.Menu {
                    id: audioMenu
                    y: -height

                    Repeater {
                        model: root.vm.audioTracks

                        Controls.MenuItem {
                            id: audioTrackItem
                            required property var modelData
                            text: modelData.label
                            checkable: true
                            checked: modelData.mpvId === root.vm.activeAudioId
                            onTriggered: root.vm.selectAudioTrack(audioTrackItem.modelData.mpvId)
                        }
                    }
                }
            }

            // Subtitle tracks menu
            Controls.Button {
                id: subButton
                text: qsTr("Subtitles")
                icon.name: "media-view-subtitles-symbolic"
                enabled: root.vm.subtitleTracks.length > 0
                onClicked: {
                    root.userInteracted()
                    subtitleMenu.open()
                }

                Controls.Menu {
                    id: subtitleMenu
                    y: -height

                    Controls.MenuItem {
                        text: qsTr("Off")
                        checkable: true
                        checked: root.vm.activeSubtitleId < 0
                        onTriggered: root.vm.selectSubtitleTrack(-1)
                    }

                    Controls.MenuSeparator {}

                    Repeater {
                        model: root.vm.subtitleTracks

                        Controls.MenuItem {
                            id: subTrackItem
                            required property var modelData
                            text: modelData.label
                            checkable: true
                            checked: modelData.mpvId === root.vm.activeSubtitleId
                            onTriggered: root.vm.selectSubtitleTrack(subTrackItem.modelData.mpvId)
                        }
                    }

                    Controls.MenuSeparator {}

                    Controls.MenuItem {
                        text: qsTr("Load Subtitle File...")
                        icon.name: "document-open"
                        onTriggered: subtitleDialog.open()
                    }
                }

                FileDialog {
                    id: subtitleDialog
                    title: qsTr("Select Subtitle File")
                    nameFilters: [
                        qsTr("Subtitle files (*.srt *.ass *.ssa *.vtt *.sub)"),
                        qsTr("All files (*)")
                    ]
                    onAccepted: {
                        root.vm.loadExternalSubtitle(selectedFile)
                        root.userInteracted()
                    }
                    onRejected: root.userInteracted()
                }
            }

            Controls.Button {
                icon.name: root.isFullscreen ? "view-restore" : "view-fullscreen"
                text: root.isFullscreen ? qsTr("Windowed") : qsTr("Fullscreen")
                onClicked: {
                    root.userInteracted()
                    root.toggleFullscreen()
                }
            }
        }
    }
}
