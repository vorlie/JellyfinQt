pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI

ColumnLayout {
    id: root

    required property string title
    required property MediaListModel itemsModel
    property bool landscape: false
    property bool showViewAll: false

    signal itemActivated(string itemId)
    signal viewAllClicked()

    spacing: Kirigami.Units.smallSpacing
    visible: itemsModel.count > 0

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Heading {
            text: root.title
            level: 3
            Layout.fillWidth: true
        }

        Controls.Button {
            visible: root.showViewAll
            text: qsTr("View All")
            flat: true
            icon.name: "go-next"
            onClicked: root.viewAllClicked()
        }
    }

    ListView {
        id: rowList
        Layout.fillWidth: true
        implicitHeight: root.landscape ? 205 : 298
        orientation: ListView.Horizontal
        spacing: Kirigami.Units.mediumSpacing
        clip: true
        model: root.itemsModel

        Controls.ScrollBar.horizontal: Controls.ScrollBar {
            policy: rowList.contentWidth > rowList.width ? Controls.ScrollBar.AsNeeded : Controls.ScrollBar.AlwaysOff
        }

        delegate: MediaCard {
            required property string itemId
            required property string name
            required property string subtitle
            required property string posterUrl
            required property string thumbUrl
            required property double progress
            required property bool played
            required property int unplayedCount

            mediaId: itemId
            mediaTitle: name
            mediaSubtitle: subtitle
            landscape: root.landscape
            mediaImageUrl: root.landscape ? (thumbUrl.length > 0 ? thumbUrl : posterUrl) : posterUrl
            mediaProgress: progress
            mediaPlayed: played
            mediaUnplayedCount: unplayedCount
            onClicked: function(clickedId) { root.itemActivated(clickedId) }
        }
    }
}
