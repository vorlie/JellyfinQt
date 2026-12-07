pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI
import "../components"

Item {
    id: root

    readonly property HomeViewModel vm: AppViewModel.home

    Controls.ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.largeSpacing

            Item { implicitHeight: Kirigami.Units.smallSpacing }

            RowLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                Layout.rightMargin: Kirigami.Units.largeSpacing * 2

                Kirigami.Heading {
                    text: qsTr("Home")
                    level: 1
                    Layout.fillWidth: true
                }

                Controls.BusyIndicator {
                    running: root.vm.loading
                    visible: root.vm.loading
                }
            }

            Kirigami.InlineMessage {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                Layout.rightMargin: Kirigami.Units.largeSpacing * 2
                type: Kirigami.MessageType.Error
                text: root.vm.errorMessage
                visible: root.vm.errorMessage.length > 0
            }

            MediaRow {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                Layout.rightMargin: Kirigami.Units.largeSpacing * 2
                title: qsTr("Continue Watching")
                itemsModel: root.vm.continueWatchingModel
                landscape: true
                onItemActivated: function(itemId) { AppViewModel.openItemDetail(itemId) }
            }

            MediaRow {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                Layout.rightMargin: Kirigami.Units.largeSpacing * 2
                title: qsTr("Next Up")
                itemsModel: root.vm.nextUpModel
                landscape: true
                onItemActivated: function(itemId) { AppViewModel.openItemDetail(itemId) }
            }

            Repeater {
                model: root.vm.latestSections

                MediaRow {
                    id: latestRow
                    required property LatestLibrarySection modelData
                    Layout.fillWidth: true
                    Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                    Layout.rightMargin: Kirigami.Units.largeSpacing * 2
                    title: qsTr("Latest in %1").arg(modelData.libraryName)
                    itemsModel: modelData.itemsModel
                    landscape: false
                    showViewAll: true
                    onItemActivated: function(itemId) { AppViewModel.openItemDetail(itemId) }
                    onViewAllClicked: AppViewModel.navigateLibrary(
                        latestRow.modelData.libraryId,
                        latestRow.modelData.libraryName,
                        latestRow.modelData.collectionType)
                }
            }

            Kirigami.PlaceholderMessage {
                Layout.fillWidth: true
                Layout.topMargin: Kirigami.Units.largeSpacing * 4
                visible: !root.vm.loading && root.vm.empty
                icon.name: "applications-multimedia"
                text: qsTr("Nothing on Home yet")
                explanation: qsTr("Your Jellyfin libraries are empty or no items were returned.")
            }

            Item { implicitHeight: Kirigami.Units.largeSpacing }
        }
    }
}
