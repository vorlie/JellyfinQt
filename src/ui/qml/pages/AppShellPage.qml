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

    Shortcut {
        sequences: ["Ctrl+K", "Ctrl+F"]
        onActivated: AppViewModel.navigateSearch()
    }

    Shortcut {
        sequences: [StandardKey.Back, "Alt+Left"]
        enabled: AppViewModel.canGoBack
        onActivated: AppViewModel.goBack()
    }

    Shortcut {
        sequence: StandardKey.Refresh
        onActivated: AppViewModel.refreshCurrentPage()
    }

    Shortcut {
        sequence: "Ctrl+,"
        onActivated: AppViewModel.navigateSettings()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        // Sidebar
        Controls.Pane {
            Layout.fillHeight: true
            Layout.preferredWidth: 240
            padding: Kirigami.Units.mediumSpacing

            Kirigami.Theme.colorSet: Kirigami.Theme.Window

            ColumnLayout {
                anchors.fill: parent
                spacing: Kirigami.Units.smallSpacing

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Kirigami.Icon {
                        source: "user-identity"
                        implicitWidth: Kirigami.Units.iconSizes.medium
                        implicitHeight: Kirigami.Units.iconSizes.medium
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        Kirigami.Heading {
                            text: AppViewModel.currentUsername
                            level: 4
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Controls.Label {
                            text: AppViewModel.serverName
                            opacity: 0.7
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    text: qsTr("Home")
                    icon.name: "go-home"
                    highlighted: AppViewModel.currentPage === "home"
                    onClicked: AppViewModel.navigateHome()
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    text: qsTr("Search")
                    icon.name: "edit-find"
                    highlighted: AppViewModel.currentPage === "search"
                    onClicked: AppViewModel.navigateSearch()
                }

                Controls.Label {
                    text: qsTr("Libraries")
                    opacity: 0.7
                    Layout.topMargin: Kirigami.Units.smallSpacing
                    Layout.leftMargin: Kirigami.Units.smallSpacing
                }

                Controls.ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        model: AppViewModel.libraries
                        spacing: 2

                        delegate: Controls.ItemDelegate {
                            id: libDelegate
                            required property var modelData
                            width: ListView.view.width
                            text: modelData.name
                            highlighted: AppViewModel.currentPage === "library"
                                && AppViewModel.activeLibraryId === modelData.id
                            icon.name: {
                                if (libDelegate.modelData.collectionType === "movies") {
                                    return "video-x-generic"
                                }
                                if (libDelegate.modelData.collectionType === "tvshows") {
                                    return "video-television"
                                }
                                if (libDelegate.modelData.collectionType === "boxsets") {
                                    return "folder-bookmark"
                                }
                                return "folder-videos"
                            }
                            onClicked: AppViewModel.navigateLibrary(
                                libDelegate.modelData.id,
                                libDelegate.modelData.name,
                                libDelegate.modelData.collectionType)
                        }
                    }
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Controls.ItemDelegate {
                    Layout.fillWidth: true
                    text: qsTr("Settings")
                    icon.name: "configure"
                    highlighted: AppViewModel.currentPage === "settings"
                    onClicked: AppViewModel.navigateSettings()
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    Controls.Button {
                        Layout.fillWidth: true
                        text: qsTr("Refresh")
                        icon.name: "view-refresh"
                        onClicked: AppViewModel.refreshCurrentPage()
                    }

                    Controls.Button {
                        text: qsTr("Sign Out")
                        icon.name: "system-log-out"
                        enabled: !AppViewModel.busy
                        onClicked: AppViewModel.logout()
                    }
                }
            }
        }

        Kirigami.Separator {
            Layout.fillHeight: true
        }

        // Main view area
        Controls.Pane {
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 0

            Kirigami.Theme.colorSet: Kirigami.Theme.View
            background: Rectangle {
                color: Kirigami.Theme.backgroundColor
            }

            Loader {
                anchors.fill: parent
                sourceComponent: {
                    if (AppViewModel.currentPage === "library") {
                        return libraryPageComponent
                    }
                    if (AppViewModel.currentPage === "search") {
                        return searchPageComponent
                    }
                    if (AppViewModel.currentPage === "detail") {
                        return detailPageComponent
                    }
                    if (AppViewModel.currentPage === "settings") {
                        return settingsPageComponent
                    }
                    return homePageComponent
                }
            }

            Component {
                id: homePageComponent
                HomePage {}
            }

            Component {
                id: libraryPageComponent
                LibraryPage {}
            }

            Component {
                id: searchPageComponent
                SearchPage {}
            }

            Component {
                id: detailPageComponent
                DetailPage {}
            }

            Component {
                id: settingsPageComponent
                SettingsPage {}
            }
        }
    }
}
