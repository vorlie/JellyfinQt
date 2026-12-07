pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI

Controls.Page {
    id: root

    Kirigami.Theme.colorSet: Kirigami.Theme.Window
    background: Rectangle {
        color: Kirigami.Theme.backgroundColor
    }

    Controls.ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: Math.min(parent.width - Kirigami.Units.largeSpacing * 4, 560)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Kirigami.Units.largeSpacing

            Item {
                implicitHeight: Kirigami.Units.largeSpacing * 2
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.mediumSpacing

                Kirigami.Icon {
                    source: "applications-multimedia"
                    implicitWidth: Kirigami.Units.iconSizes.large
                    implicitHeight: Kirigami.Units.iconSizes.large
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2

                    Kirigami.Heading {
                        text: qsTr("JellyfinQt")
                        level: 1
                    }

                    Controls.Label {
                        text: qsTr("Native Linux desktop client for Jellyfin")
                        opacity: 0.75
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                Controls.BusyIndicator {
                    running: AppViewModel.busy
                    visible: AppViewModel.busy
                }
            }

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                type: Kirigami.MessageType.Error
                text: AppViewModel.errorMessage
                visible: AppViewModel.errorMessage.length > 0
                showCloseButton: true
                onVisibleChanged: {
                    if (!visible && AppViewModel.errorMessage.length > 0) {
                        AppViewModel.clearError()
                    }
                }
            }

            // Server connection section
            Controls.Frame {
                Layout.fillWidth: true

                ColumnLayout {
                    anchors.fill: parent
                    spacing: Kirigami.Units.mediumSpacing

                    Kirigami.Heading {
                        text: qsTr("Server Connection")
                        level: 3
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Controls.TextField {
                            id: urlField
                            Layout.fillWidth: true
                            placeholderText: qsTr("https://jellyfin.example.com or http://192.168.1.10:8096")
                            text: AppViewModel.serverUrl
                            enabled: !AppViewModel.busy
                            onAccepted: AppViewModel.connectToServer(text)
                        }

                        Controls.Button {
                            text: qsTr("Connect")
                            icon.name: "network-connect"
                            enabled: !AppViewModel.busy && urlField.text.trim().length > 0
                            onClicked: AppViewModel.connectToServer(urlField.text)
                        }

                        Controls.Button {
                            text: qsTr("Scan LAN")
                            icon.name: "network-workgroup"
                            enabled: !AppViewModel.busy
                            onClicked: AppViewModel.discoverServers()
                        }
                    }

                    // Saved servers
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        visible: AppViewModel.savedServers.length > 0 && !AppViewModel.needsAuth

                        Controls.Label {
                            text: qsTr("Saved Servers")
                            opacity: 0.75
                        }

                        Repeater {
                            model: AppViewModel.savedServers

                            RowLayout {
                                id: savedRow
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: Kirigami.Units.smallSpacing

                                Controls.ItemDelegate {
                                    Layout.fillWidth: true
                                    icon.name: "network-server"
                                    text: savedRow.modelData.lastUsername.length > 0
                                        ? qsTr("%1 (%2 · %3)").arg(
                                            savedRow.modelData.name,
                                            savedRow.modelData.url,
                                            savedRow.modelData.lastUsername)
                                        : qsTr("%1 (%2)").arg(
                                            savedRow.modelData.name,
                                            savedRow.modelData.url)
                                    enabled: !AppViewModel.busy
                                    onClicked: {
                                        urlField.text = savedRow.modelData.url
                                        AppViewModel.connectToSavedServer(savedRow.modelData.id)
                                    }
                                }

                                Controls.Button {
                                    flat: true
                                    icon.name: "edit-delete"
                                    enabled: !AppViewModel.busy
                                    Controls.ToolTip.visible: hovered
                                    Controls.ToolTip.text: qsTr("Remove saved server")
                                    onClicked: AppViewModel.removeSavedServer(savedRow.modelData.id)
                                }
                            }
                        }
                    }

                    // Discovered servers
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        visible: AppViewModel.discoveredServers.length > 0

                        Controls.Label {
                            text: qsTr("Discovered Servers")
                            opacity: 0.75
                        }

                        Repeater {
                            model: AppViewModel.discoveredServers

                            Controls.ItemDelegate {
                                id: discoveredDelegate
                                required property var modelData
                                Layout.fillWidth: true
                                text: qsTr("%1 (%2)").arg(discoveredDelegate.modelData.name, discoveredDelegate.modelData.address)
                                icon.name: "network-server"
                                onClicked: {
                                    urlField.text = discoveredDelegate.modelData.address
                                    AppViewModel.connectToServer(discoveredDelegate.modelData.address)
                                }
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: AppViewModel.serverName.length > 0
                        spacing: Kirigami.Units.smallSpacing

                        Kirigami.Icon {
                            source: "emblem-checked"
                            implicitWidth: Kirigami.Units.iconSizes.small
                            implicitHeight: Kirigami.Units.iconSizes.small
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: qsTr("Connected to %1 (v%2)")
                                .arg(AppViewModel.serverName)
                                .arg(AppViewModel.serverVersion)
                            wrapMode: Text.WordWrap
                        }

                        Controls.Button {
                            text: qsTr("Change")
                            flat: true
                            visible: AppViewModel.needsAuth
                            onClicked: AppViewModel.disconnectServer()
                        }
                    }
                }
            }

            // Authentication section
            Controls.Frame {
                Layout.fillWidth: true
                visible: AppViewModel.needsAuth

                ColumnLayout {
                    anchors.fill: parent
                    spacing: Kirigami.Units.mediumSpacing

                    Kirigami.Heading {
                        text: qsTr("Sign In")
                        level: 3
                    }

                    // Quick user chips
                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        visible: AppViewModel.publicUsers.length > 0

                        Repeater {
                            model: AppViewModel.publicUsers

                            Controls.Button {
                                id: userChip
                                required property var modelData
                                text: modelData.name
                                icon.name: "user-identity"
                                flat: usernameField.text !== modelData.name
                                onClicked: {
                                    usernameField.text = userChip.modelData.name
                                    passwordField.forceActiveFocus()
                                }
                            }
                        }
                    }

                    Controls.TextField {
                        id: usernameField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Username")
                        enabled: !AppViewModel.busy && !AppViewModel.quickConnectPending
                        onAccepted: passwordField.forceActiveFocus()
                    }

                    Controls.TextField {
                        id: passwordField
                        Layout.fillWidth: true
                        placeholderText: qsTr("Password")
                        echoMode: TextInput.Password
                        enabled: !AppViewModel.busy && !AppViewModel.quickConnectPending
                        onAccepted: AppViewModel.login(usernameField.text, passwordField.text)
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Controls.Button {
                            text: qsTr("Sign In")
                            icon.name: "dialog-ok-apply"
                            highlighted: true
                            enabled: !AppViewModel.busy && !AppViewModel.quickConnectPending
                                && usernameField.text.trim().length > 0
                            onClicked: AppViewModel.login(usernameField.text, passwordField.text)
                        }

                        Controls.Button {
                            text: qsTr("Quick Connect")
                            icon.name: "view-barcode-qr"
                            visible: AppViewModel.quickConnectEnabled && !AppViewModel.quickConnectPending
                            enabled: !AppViewModel.busy
                            onClicked: AppViewModel.startQuickConnect()
                        }

                        Item {
                            Layout.fillWidth: true
                        }
                    }

                    // Quick Connect pending panel
                    Controls.Frame {
                        Layout.fillWidth: true
                        visible: AppViewModel.quickConnectPending

                        RowLayout {
                            anchors.fill: parent
                            spacing: Kirigami.Units.mediumSpacing

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Controls.Label {
                                    text: qsTr("Enter this code in your Jellyfin client or dashboard:")
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }

                                Kirigami.Heading {
                                    text: AppViewModel.quickConnectCode
                                    level: 1
                                }
                            }

                            Controls.Button {
                                text: qsTr("Cancel")
                                icon.name: "dialog-cancel"
                                onClicked: AppViewModel.cancelQuickConnect()
                            }
                        }
                    }
                }
            }

            // Inherited desktop theme footer
            Controls.Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                opacity: 0.65
                wrapMode: Text.WordWrap
                text: qsTr("Style: %1 · Quick: %2 · Icons: %3 · Font: %4")
                    .arg(AppViewModel.activeStyleName)
                    .arg(AppViewModel.activeQuickStyleName)
                    .arg(AppViewModel.activeIconTheme)
                    .arg(AppViewModel.activeFontSummary)
            }

            Item {
                implicitHeight: Kirigami.Units.largeSpacing
            }
        }
    }
}
