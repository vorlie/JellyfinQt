pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI
import "../components"

ColumnLayout {
    id: root

    readonly property SearchViewModel vm: AppViewModel.search

    spacing: 0

    Controls.Pane {
        Layout.fillWidth: true
        padding: Kirigami.Units.largeSpacing

        Kirigami.Theme.colorSet: Kirigami.Theme.Header
        background: Rectangle {
            color: Kirigami.Theme.backgroundColor
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.mediumSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Controls.TextField {
                    id: searchInput
                    Layout.fillWidth: true
                    placeholderText: qsTr("Search movies, shows, episodes...")
                    text: root.vm.query
                    onTextChanged: root.vm.query = text
                    onAccepted: root.vm.executeSearchNow()

                    Component.onCompleted: forceActiveFocus()
                }

                Controls.Button {
                    text: qsTr("Clear")
                    icon.name: "edit-clear"
                    visible: searchInput.text.length > 0
                    onClicked: {
                        searchInput.text = ""
                        root.vm.query = ""
                    }
                }

                Controls.BusyIndicator {
                    running: root.vm.loading
                    visible: root.vm.loading
                }
            }

            RowLayout {
                spacing: Kirigami.Units.smallSpacing

                Controls.Button {
                    text: qsTr("All")
                    highlighted: root.vm.typeFilter === ""
                    onClicked: root.vm.typeFilter = ""
                }
                Controls.Button {
                    text: qsTr("Movies")
                    highlighted: root.vm.typeFilter === "Movie"
                    onClicked: root.vm.typeFilter = "Movie"
                }
                Controls.Button {
                    text: qsTr("Shows")
                    highlighted: root.vm.typeFilter === "Series"
                    onClicked: root.vm.typeFilter = "Series"
                }
                Controls.Button {
                    text: qsTr("Episodes")
                    highlighted: root.vm.typeFilter === "Episode"
                    onClicked: root.vm.typeFilter = "Episode"
                }
                Controls.Button {
                    text: qsTr("Collections")
                    highlighted: root.vm.typeFilter === "BoxSet"
                    onClicked: root.vm.typeFilter = "BoxSet"
                }
            }
        }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        GridView {
            id: resultsGrid
            anchors.fill: parent
            anchors.margins: Kirigami.Units.largeSpacing * 2
            clip: true
            model: root.vm.resultsModel

            readonly property int targetCellWidth: 184
            readonly property int columnCount: Math.max(2, Math.floor(width / targetCellWidth))
            cellWidth: Math.floor(width / columnCount)
            cellHeight: 306

            Controls.ScrollBar.vertical: Controls.ScrollBar {}

            delegate: Item {
                required property string itemId
                required property string name
                required property string subtitle
                required property string posterUrl
                required property double progress
                required property bool played
                required property int unplayedCount

                width: resultsGrid.cellWidth
                height: resultsGrid.cellHeight

                MediaCard {
                    anchors.horizontalCenter: parent.horizontalCenter
                    cardWidth: Math.min(164, resultsGrid.cellWidth - Kirigami.Units.mediumSpacing)
                    mediaId: parent.itemId
                    mediaTitle: parent.name
                    mediaSubtitle: parent.subtitle
                    mediaImageUrl: parent.posterUrl
                    mediaProgress: parent.progress
                    mediaPlayed: parent.played
                    mediaUnplayedCount: parent.unplayedCount
                    onClicked: function(clickedId) { AppViewModel.openItemDetail(clickedId) }
                }
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: Math.min(parent.width - 64, 420)
            visible: root.vm.query.trim().length === 0
            icon.name: "edit-find"
            text: qsTr("Search your Jellyfin library")
            explanation: qsTr("Start typing to find movies, TV series, or episodes.")
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            width: Math.min(parent.width - 64, 420)
            visible: root.vm.query.trim().length > 0 && !root.vm.loading && root.vm.resultsModel.count === 0
            icon.name: "edit-none"
            text: qsTr("No matching results")
            explanation: qsTr("Try another search term or switch the type filter.")
        }
    }
}
