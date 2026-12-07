pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI
import "../components"

ColumnLayout {
    id: root

    readonly property LibraryViewModel vm: AppViewModel.library

    spacing: 0

    // Library toolbar
    Controls.Pane {
        Layout.fillWidth: true
        padding: Kirigami.Units.largeSpacing

        Kirigami.Theme.colorSet: Kirigami.Theme.Header
        background: Rectangle {
            color: Kirigami.Theme.backgroundColor
        }

        RowLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.mediumSpacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0

                Kirigami.Heading {
                    text: root.vm.libraryName
                    level: 2
                }

                Controls.Label {
                    text: qsTr("%1 items").arg(root.vm.totalCount)
                    opacity: 0.7
                }
            }

            Controls.CheckBox {
                text: qsTr("Unplayed only")
                checked: root.vm.unplayedOnly
                onToggled: root.vm.setUnplayedOnly(checked)
            }

            Controls.ComboBox {
                id: sortBox
                model: [
                    { label: qsTr("Title"), key: "SortName" },
                    { label: qsTr("Date Added"), key: "DateCreated" },
                    { label: qsTr("Release Date"), key: "PremiereDate" },
                    { label: qsTr("Rating"), key: "CommunityRating" }
                ]
                textRole: "label"
                onActivated: function(idx) {
                    const entry = sortBox.model[idx]
                    if (entry) {
                        root.vm.setSortBy(entry.key)
                    }
                }
            }

            Controls.Button {
                text: root.vm.sortOrder === "Ascending" ? qsTr("Asc") : qsTr("Desc")
                icon.name: root.vm.sortOrder === "Ascending" ? "view-sort-ascending" : "view-sort-descending"
                onClicked: root.vm.toggleSortOrder()
            }

            Controls.BusyIndicator {
                running: root.vm.loading
                visible: root.vm.loading
            }
        }
    }

    Kirigami.Separator {
        Layout.fillWidth: true
    }

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        Layout.margins: Kirigami.Units.largeSpacing
        type: Kirigami.MessageType.Error
        text: root.vm.errorMessage
        visible: root.vm.errorMessage.length > 0
    }

    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        GridView {
            id: grid
            anchors.fill: parent
            anchors.margins: Kirigami.Units.largeSpacing * 2
            clip: true
            model: root.vm.itemsModel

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

                width: grid.cellWidth
                height: grid.cellHeight

                MediaCard {
                    anchors.horizontalCenter: parent.horizontalCenter
                    cardWidth: Math.min(164, grid.cellWidth - Kirigami.Units.mediumSpacing)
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
            visible: !root.vm.loading && root.vm.itemsModel.count === 0
            icon.name: "folder-videos"
            text: qsTr("No items found")
            explanation: qsTr("Try clearing filters or refreshing this library.")
        }
    }
}
