pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI

Controls.ScrollView {
    id: root

    readonly property SettingsViewModel vm: AppViewModel.settings

    contentWidth: availableWidth

    ColumnLayout {
        width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 680)
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: Kirigami.Units.largeSpacing

        Item { implicitHeight: Kirigami.Units.smallSpacing }

        Kirigami.Heading {
            text: qsTr("Settings")
            level: 1
        }

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            type: Kirigami.MessageType.Positive
            text: root.vm.statusNotice
            visible: root.vm.statusNotice.length > 0
            showCloseButton: true
            onVisibleChanged: {
                if (!visible && root.vm.statusNotice.length > 0) {
                    root.vm.clearStatusNotice()
                }
            }
        }

        // Playback section
        Controls.Frame {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.mediumSpacing

                Kirigami.Heading {
                    text: qsTr("Playback")
                    level: 3
                }

                Controls.Switch {
                    Layout.fillWidth: true
                    text: qsTr("Enable hardware video decoding (VA-API / NVDEC)")
                    checked: root.vm.hardwareDecodingEnabled
                    onToggled: root.vm.setHardwareDecodingEnabled(checked)
                }

                Controls.Switch {
                    Layout.fillWidth: true
                    text: qsTr("Prevent screen blanking and idle lock during playback")
                    checked: root.vm.inhibitIdleDuringPlayback
                    onToggled: root.vm.setInhibitIdleDuringPlayback(checked)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.mediumSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: qsTr("Maximum streaming bitrate")
                    }

                    Controls.ComboBox {
                        id: bitrateCombo
                        readonly property var options: [
                            { label: qsTr("Direct / 120 Mbps"), value: 120000000 },
                            { label: qsTr("40 Mbps"), value: 40000000 },
                            { label: qsTr("20 Mbps"), value: 20000000 },
                            { label: qsTr("10 Mbps"), value: 10000000 },
                            { label: qsTr("5 Mbps"), value: 5000000 }
                        ]
                        model: options
                        textRole: "label"
                        currentIndex: {
                            for (let i = 0; i < options.length; ++i) {
                                if (options[i].value === root.vm.maxStreamingBitrate) {
                                    return i
                                }
                            }
                            return 0
                        }
                        onActivated: function(idx) {
                            const entry = options[idx]
                            if (entry) {
                                root.vm.setMaxStreamingBitrate(entry.value)
                            }
                        }
                    }
                }
            }
        }

        // Discord Rich Presence section
        Controls.Frame {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.mediumSpacing

                Kirigami.Heading {
                    text: qsTr("Discord Rich Presence")
                    level: 3
                }

                Controls.Switch {
                    Layout.fillWidth: true
                    text: qsTr("Share watching status on Discord (IPC)")
                    checked: root.vm.discordRpcEnabled
                    onToggled: root.vm.setDiscordRpcEnabled(checked)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    enabled: root.vm.discordRpcEnabled

                    Controls.Label {
                        text: qsTr("Application ID:")
                    }

                    Controls.TextField {
                        id: discordAppIdField
                        Layout.fillWidth: true
                        text: root.vm.discordClientId
                        placeholderText: qsTr("Discord Application ID")
                        onAccepted: root.vm.setDiscordClientId(text)
                    }

                    Controls.Button {
                        text: qsTr("Apply")
                        onClicked: root.vm.setDiscordClientId(discordAppIdField.text)
                    }

                    Controls.Button {
                        text: qsTr("Reset")
                        onClicked: {
                            root.vm.setDiscordClientId("")
                            discordAppIdField.text = root.vm.discordClientId
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    enabled: root.vm.discordRpcEnabled

                    Controls.Label {
                        text: qsTr("Imgur Client ID:")
                    }

                    Controls.TextField {
                        id: imgurClientIdField
                        Layout.fillWidth: true
                        text: root.vm.imgurClientId
                        placeholderText: qsTr("Optional Imgur Client ID for local-server covers")
                        onAccepted: root.vm.setImgurClientId(text)
                    }

                    Controls.Button {
                        text: qsTr("Apply")
                        onClicked: root.vm.setImgurClientId(imgurClientIdField.text)
                    }

                    Controls.Button {
                        text: qsTr("Clear")
                        onClicked: {
                            root.vm.clearImgurClientId()
                            imgurClientIdField.text = ""
                        }
                    }
                }

                Controls.Label {
                    Layout.fillWidth: true
                    text: qsTr("Optional: supply an Imgur Client ID to upload movie/series covers from local servers (cached locally). When blank, Discord shows the default JellyfinQt icon or public HTTPS server artwork.")
                    wrapMode: Text.WordWrap
                    opacity: 0.7
                }
            }
        }

        // Cache & Storage section
        Controls.Frame {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.mediumSpacing

                Kirigami.Heading {
                    text: qsTr("Storage & Cache")
                    level: 3
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: qsTr("Cached artwork disk usage: %1").arg(root.vm.imageCacheSizeText)
                    }

                    Controls.Button {
                        text: qsTr("Clear Artwork Cache")
                        icon.name: "edit-clear"
                        onClicked: root.vm.clearImageCache()
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Label {
                        Layout.fillWidth: true
                        text: qsTr("Local metadata cache (SQLite)")
                    }

                    Controls.Button {
                        text: qsTr("Clear Metadata Cache")
                        icon.name: "edit-clear"
                        onClicked: root.vm.clearMetadataCache()
                    }
                }
            }
        }

        // Desktop integration diagnostics
        Controls.Frame {
            Layout.fillWidth: true

            ColumnLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Heading {
                    text: qsTr("Desktop Integration")
                    level: 3
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Kirigami.Units.largeSpacing
                    rowSpacing: Kirigami.Units.smallSpacing

                    Controls.Label { text: qsTr("QStyle:"); opacity: 0.7 }
                    Controls.Label { text: AppViewModel.activeStyleName }

                    Controls.Label { text: qsTr("Quick Controls:"); opacity: 0.7 }
                    Controls.Label { text: AppViewModel.activeQuickStyleName }

                    Controls.Label { text: qsTr("Icon Theme:"); opacity: 0.7 }
                    Controls.Label { text: AppViewModel.activeIconTheme }

                    Controls.Label { text: qsTr("System Font:"); opacity: 0.7 }
                    Controls.Label { text: AppViewModel.activeFontSummary }

                    Controls.Label { text: qsTr("Idle Inhibitor:"); opacity: 0.7 }
                    Controls.Label { text: root.vm.idleInhibitorBackend }

                    Controls.Label { text: qsTr("MPRIS2 Service:"); opacity: 0.7 }
                    Controls.Label { text: root.vm.mprisBusName }

                    Controls.Label { text: qsTr("Discord RPC:"); opacity: 0.7 }
                    Controls.Label { text: root.vm.discordStatus }
                }
            }
        }

        Item { implicitHeight: Kirigami.Units.largeSpacing }
    }
}
