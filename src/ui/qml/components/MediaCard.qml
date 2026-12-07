pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: root

    required property string mediaId
    required property string mediaTitle
    property string mediaSubtitle: ""
    property string mediaImageUrl: ""
    property double mediaProgress: 0.0
    property bool mediaPlayed: false
    property int mediaUnplayedCount: 0
    property bool landscape: false
    property real cardWidth: landscape ? 260 : 164
    property real artHeight: landscape ? Math.round(cardWidth * 9 / 16) : Math.round(cardWidth * 3 / 2)

    signal clicked(string itemId)

    implicitWidth: cardWidth
    implicitHeight: artHeight + Kirigami.Units.smallSpacing * 2 + titleLabel.implicitHeight + (mediaSubtitle.length > 0 ? subtitleLabel.implicitHeight + 2 : 0)

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: root.artHeight

            Rectangle {
                id: artFrame
                anchors.fill: parent
                radius: Kirigami.Units.smallSpacing
                clip: true

                Kirigami.Theme.colorSet: Kirigami.Theme.Button
                color: Kirigami.Theme.backgroundColor
                border.width: hoverArea.containsMouse ? 2 : 1
                border.color: hoverArea.containsMouse
                    ? Kirigami.Theme.highlightColor
                    : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.12)

                Kirigami.Icon {
                    anchors.centerIn: parent
                    source: root.landscape ? "video-television" : "video-x-generic"
                    implicitWidth: Kirigami.Units.iconSizes.large
                    implicitHeight: Kirigami.Units.iconSizes.large
                    opacity: 0.35
                    visible: posterImage.status !== Image.Ready
                }

                Image {
                    id: posterImage
                    anchors.fill: parent
                    anchors.margins: 1
                    source: root.mediaImageUrl
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                    opacity: status === Image.Ready ? 1.0 : 0.0

                    Behavior on opacity {
                        NumberAnimation { duration: Kirigami.Units.shortDuration }
                    }
                }

                // Played checkmark or unplayed episode count pill
                Rectangle {
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: Kirigami.Units.smallSpacing
                    radius: height / 2
                    visible: root.mediaPlayed || root.mediaUnplayedCount > 0
                    width: root.mediaPlayed && root.mediaUnplayedCount <= 0 ? 24 : Math.max(24, badgeText.implicitWidth + 12)
                    height: 24

                    Kirigami.Theme.colorSet: Kirigami.Theme.Selection
                    color: Kirigami.Theme.backgroundColor

                    Kirigami.Icon {
                        anchors.centerIn: parent
                        source: "checkmark"
                        implicitWidth: 14
                        implicitHeight: 14
                        visible: root.mediaPlayed && root.mediaUnplayedCount <= 0
                        color: Kirigami.Theme.textColor
                    }

                    Controls.Label {
                        id: badgeText
                        anchors.centerIn: parent
                        visible: root.mediaUnplayedCount > 0
                        text: root.mediaUnplayedCount > 99 ? "99+" : String(root.mediaUnplayedCount)
                        font.pixelSize: 11
                        font.bold: true
                        color: Kirigami.Theme.textColor
                    }
                }

                // Resume progress bar
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 4
                    visible: root.mediaProgress > 0.01 && root.mediaProgress < 0.98
                    color: Qt.rgba(0, 0, 0, 0.55)

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * Math.min(1.0, Math.max(0.0, root.mediaProgress))
                        color: Kirigami.Theme.highlightColor
                    }
                }

                MouseArea {
                    id: hoverArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.clicked(root.mediaId)
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Controls.Label {
                id: titleLabel
                Layout.fillWidth: true
                text: root.mediaTitle
                elide: Text.ElideRight
                font.weight: Font.Medium
            }

            Controls.Label {
                id: subtitleLabel
                Layout.fillWidth: true
                text: root.mediaSubtitle
                elide: Text.ElideRight
                opacity: 0.7
                visible: root.mediaSubtitle.length > 0
            }
        }
    }
}
