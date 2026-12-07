pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import JellyfinQt.UI
import "../components"

ColumnLayout {
    id: root

    readonly property DetailViewModel vm: AppViewModel.detail

    spacing: 0

    // Top bar
    Controls.Pane {
        Layout.fillWidth: true
        padding: Kirigami.Units.mediumSpacing

        Kirigami.Theme.colorSet: Kirigami.Theme.Header
        background: Rectangle {
            color: Kirigami.Theme.backgroundColor
        }

        RowLayout {
            anchors.fill: parent
            spacing: Kirigami.Units.smallSpacing

            Controls.Button {
                text: qsTr("Back")
                icon.name: "go-previous"
                enabled: AppViewModel.canGoBack
                onClicked: AppViewModel.goBack()
            }

            Kirigami.Heading {
                Layout.fillWidth: true
                text: root.vm.seriesName.length > 0 && root.vm.type === "Episode"
                    ? qsTr("%1 — %2").arg(root.vm.seriesName, root.vm.name)
                    : root.vm.name
                level: 3
                elide: Text.ElideRight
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

    Controls.ScrollView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth

        ColumnLayout {
            width: parent.width
            spacing: Kirigami.Units.largeSpacing

            // Backdrop hero banner
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: root.vm.backdropUrl.length > 0 ? 280 : 32
                clip: true

                Image {
                    anchors.fill: parent
                    source: root.vm.backdropUrl
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                    visible: root.vm.backdropUrl.length > 0
                }

                Rectangle {
                    anchors.fill: parent
                    visible: root.vm.backdropUrl.length > 0
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Qt.rgba(Kirigami.Theme.backgroundColor.r, Kirigami.Theme.backgroundColor.g, Kirigami.Theme.backgroundColor.b, 0.25) }
                        GradientStop { position: 1.0; color: Kirigami.Theme.backgroundColor }
                    }
                }
            }

            // Main detail card content
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: Kirigami.Units.largeSpacing * 2
                Layout.rightMargin: Kirigami.Units.largeSpacing * 2
                Layout.topMargin: root.vm.backdropUrl.length > 0 ? -120 : 0
                spacing: Kirigami.Units.largeSpacing

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    type: Kirigami.MessageType.Error
                    text: root.vm.errorMessage
                    visible: root.vm.errorMessage.length > 0
                }

                Kirigami.InlineMessage {
                    Layout.fillWidth: true
                    type: Kirigami.MessageType.Information
                    text: root.vm.statusNotice
                    visible: root.vm.statusNotice.length > 0
                    showCloseButton: true
                    onVisibleChanged: {
                        if (!visible && root.vm.statusNotice.length > 0) {
                            root.vm.clearStatusNotice()
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.largeSpacing * 1.5

                    // Poster
                    Rectangle {
                        Layout.preferredWidth: 196
                        Layout.preferredHeight: 294
                        Layout.alignment: Qt.AlignTop
                        radius: Kirigami.Units.smallSpacing
                        clip: true
                        Kirigami.Theme.colorSet: Kirigami.Theme.Button
                        color: Kirigami.Theme.backgroundColor
                        border.width: 1
                        border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.15)

                        Kirigami.Icon {
                            anchors.centerIn: parent
                            source: root.vm.isSeries ? "video-television" : (root.vm.isCollection ? "folder-bookmark" : "video-x-generic")
                            implicitWidth: Kirigami.Units.iconSizes.huge
                            implicitHeight: Kirigami.Units.iconSizes.huge
                            opacity: 0.35
                            visible: detailPoster.status !== Image.Ready
                        }

                        Image {
                            id: detailPoster
                            anchors.fill: parent
                            source: root.vm.posterUrl
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            cache: false
                        }
                    }

                    // Metadata & Actions
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        spacing: Kirigami.Units.mediumSpacing

                        Kirigami.Heading {
                            Layout.fillWidth: true
                            text: root.vm.name
                            level: 1
                            wrapMode: Text.WordWrap
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: root.vm.tagline
                            visible: root.vm.tagline.length > 0
                            font.italic: true
                            opacity: 0.8
                            wrapMode: Text.WordWrap
                        }

                        // Metadata pills
                        Flow {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Label {
                                visible: root.vm.productionYear > 0
                                text: String(root.vm.productionYear)
                                opacity: 0.85
                            }
                            Controls.Label {
                                visible: root.vm.officialRating.length > 0
                                text: "· " + root.vm.officialRating
                                opacity: 0.85
                            }
                            Controls.Label {
                                visible: root.vm.durationText.length > 0
                                text: "· " + root.vm.durationText
                                opacity: 0.85
                            }
                            Controls.Label {
                                visible: root.vm.communityRating > 0
                                text: "· ★ " + root.vm.communityRating.toFixed(1)
                                opacity: 0.85
                            }
                        }

                        // Stream badges
                        Flow {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing
                            visible: root.vm.mediaBadges.length > 0

                            Repeater {
                                model: root.vm.mediaBadges

                                Rectangle {
                                    id: badgePill
                                    required property string modelData
                                    width: badgeLabel.implicitWidth + 14
                                    height: badgeLabel.implicitHeight + 6
                                    radius: 4
                                    Kirigami.Theme.colorSet: Kirigami.Theme.Button
                                    color: Kirigami.Theme.backgroundColor
                                    border.width: 1
                                    border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.2)

                                    Controls.Label {
                                        id: badgeLabel
                                        anchors.centerIn: parent
                                        text: badgePill.modelData
                                        font.pixelSize: 11
                                        font.bold: true
                                    }
                                }
                            }
                        }

                        // Action buttons
                        Flow {
                            Layout.fillWidth: true
                            spacing: Kirigami.Units.smallSpacing

                            Controls.Button {
                                visible: !root.vm.isSeries && !root.vm.isCollection && root.vm.canResume
                                highlighted: true
                                text: qsTr("Resume (%1)").arg(root.vm.resumeText)
                                icon.name: "media-playback-start"
                                onClicked: root.vm.requestPlay(root.vm.itemId, root.vm.resumeTicks)
                            }

                            Controls.Button {
                                visible: !root.vm.isSeries && !root.vm.isCollection
                                highlighted: !root.vm.canResume
                                text: root.vm.canResume ? qsTr("Play from Beginning") : qsTr("Play")
                                icon.name: "media-playback-start"
                                onClicked: root.vm.requestPlay(root.vm.itemId, 0)
                            }

                            Controls.Button {
                                text: root.vm.played ? qsTr("Watched") : qsTr("Mark Watched")
                                icon.name: root.vm.played ? "emblem-checked" : "checkmark"
                                checked: root.vm.played
                                onClicked: root.vm.togglePlayed()
                            }

                            Controls.Button {
                                text: root.vm.isFavorite ? qsTr("Favorited") : qsTr("Favorite")
                                icon.name: root.vm.isFavorite ? "emblem-favorite" : "favorite"
                                checked: root.vm.isFavorite
                                onClicked: root.vm.toggleFavorite()
                            }

                            Controls.Button {
                                visible: root.vm.seriesId.length > 0 && root.vm.type === "Episode"
                                text: qsTr("View Series")
                                icon.name: "video-television"
                                onClicked: AppViewModel.openItemDetail(root.vm.seriesId)
                            }
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            text: root.vm.overview
                            visible: root.vm.overview.length > 0
                            wrapMode: Text.WordWrap
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            visible: root.vm.genres.length > 0
                            text: qsTr("Genres: %1").arg(root.vm.genres.join(", "))
                            opacity: 0.75
                            wrapMode: Text.WordWrap
                        }

                        Controls.Label {
                            Layout.fillWidth: true
                            visible: root.vm.studios.length > 0
                            text: qsTr("Studios: %1").arg(root.vm.studios.join(", "))
                            opacity: 0.75
                            wrapMode: Text.WordWrap
                        }
                    }
                }

                // Seasons & Episodes (for Series)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.mediumSpacing
                    visible: root.vm.isSeries

                    Kirigami.Heading {
                        text: qsTr("Seasons")
                        level: 3
                        visible: root.vm.seasonsModel.count > 0
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing
                        visible: root.vm.seasonsModel.count > 0

                        Repeater {
                            model: root.vm.seasonsModel

                            Controls.Button {
                                required property string itemId
                                required property string name
                                text: name
                                highlighted: root.vm.selectedSeasonId === itemId
                                onClicked: root.vm.selectSeason(itemId)
                            }
                        }
                    }

                    Kirigami.Heading {
                        text: qsTr("Episodes")
                        level: 3
                        visible: root.vm.episodesModel.count > 0
                    }

                    Repeater {
                        model: root.vm.episodesModel

                        Controls.Frame {
                            id: epRow
                            required property string itemId
                            required property string name
                            required property string overview
                            required property int indexNumber
                            required property string durationText
                            required property string thumbUrl
                            required property double progress
                            required property bool played
                            required property double playbackPositionTicks

                            Layout.fillWidth: true

                            RowLayout {
                                anchors.fill: parent
                                spacing: Kirigami.Units.mediumSpacing

                                Rectangle {
                                    Layout.preferredWidth: 192
                                    Layout.preferredHeight: 108
                                    radius: 4
                                    clip: true
                                    Kirigami.Theme.colorSet: Kirigami.Theme.Button
                                    color: Kirigami.Theme.backgroundColor

                                    Image {
                                        anchors.fill: parent
                                        source: epRow.thumbUrl
                                        fillMode: Image.PreserveAspectCrop
                                        asynchronous: true
                                        cache: false
                                    }

                                    Rectangle {
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.bottom: parent.bottom
                                        height: 4
                                        visible: epRow.progress > 0.01 && epRow.progress < 0.98
                                        color: Qt.rgba(0, 0, 0, 0.55)

                                        Rectangle {
                                            anchors.left: parent.left
                                            anchors.top: parent.top
                                            anchors.bottom: parent.bottom
                                            width: parent.width * Math.min(1.0, Math.max(0.0, epRow.progress))
                                            color: Kirigami.Theme.highlightColor
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 4

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: Kirigami.Units.smallSpacing

                                        Kirigami.Heading {
                                            Layout.fillWidth: true
                                            level: 4
                                            elide: Text.ElideRight
                                            text: epRow.indexNumber > 0
                                                ? qsTr("%1. %2").arg(epRow.indexNumber).arg(epRow.name)
                                                : epRow.name
                                        }

                                        Controls.Label {
                                            visible: epRow.durationText.length > 0
                                            text: epRow.durationText
                                            opacity: 0.7
                                        }
                                    }

                                    Controls.Label {
                                        Layout.fillWidth: true
                                        text: epRow.overview
                                        visible: epRow.overview.length > 0
                                        wrapMode: Text.WordWrap
                                        maximumLineCount: 3
                                        elide: Text.ElideRight
                                        opacity: 0.8
                                    }
                                }

                                ColumnLayout {
                                    spacing: Kirigami.Units.smallSpacing

                                    Controls.Button {
                                        text: epRow.playbackPositionTicks > 0 ? qsTr("Resume") : qsTr("Play")
                                        icon.name: "media-playback-start"
                                        highlighted: true
                                        onClicked: root.vm.requestPlay(epRow.itemId, epRow.playbackPositionTicks)
                                    }

                                    Controls.Button {
                                        text: epRow.played ? qsTr("Watched") : qsTr("Mark Watched")
                                        icon.name: epRow.played ? "emblem-checked" : "checkmark"
                                        onClicked: root.vm.toggleEpisodePlayed(epRow.itemId, epRow.played)
                                    }
                                }
                            }
                        }
                    }
                }

                // Collection items (for BoxSet)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.mediumSpacing
                    visible: root.vm.isCollection

                    Kirigami.Heading {
                        text: root.vm.collectionItemsModel.count > 0
                            ? qsTr("Items in Collection (%1)").arg(root.vm.collectionItemsModel.count)
                            : qsTr("Items in Collection")
                        level: 3
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.largeSpacing
                        visible: root.vm.collectionItemsModel.count > 0

                        Repeater {
                            model: root.vm.collectionItemsModel

                            MediaCard {
                                id: collectionCard
                                required property string itemId
                                required property string name
                                required property string subtitle
                                required property string posterUrl
                                required property double progress
                                required property bool played
                                required property int unplayedCount

                                cardWidth: 164
                                mediaId: collectionCard.itemId
                                mediaTitle: collectionCard.name
                                mediaSubtitle: collectionCard.subtitle
                                mediaImageUrl: collectionCard.posterUrl
                                mediaProgress: collectionCard.progress
                                mediaPlayed: collectionCard.played
                                mediaUnplayedCount: collectionCard.unplayedCount
                                onClicked: function(clickedId) { AppViewModel.openItemDetail(clickedId) }
                            }
                        }
                    }

                    Kirigami.PlaceholderMessage {
                        Layout.fillWidth: true
                        visible: !root.vm.loading && root.vm.collectionItemsModel.count === 0
                        icon.name: "folder-bookmark"
                        text: qsTr("This collection is empty")
                    }
                }

                // Chapters strip (for Movies & Episodes)
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    visible: !root.vm.isSeries && !root.vm.isCollection && root.vm.chapters.length > 0

                    Kirigami.Heading {
                        text: qsTr("Chapters")
                        level: 3
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Repeater {
                            model: root.vm.chapters

                            Controls.Button {
                                id: chapterBtn
                                required property var modelData
                                text: qsTr("%1 · %2").arg(chapterBtn.modelData.timeText, chapterBtn.modelData.title)
                                icon.name: "media-playback-start"
                                onClicked: root.vm.requestPlay(root.vm.itemId, chapterBtn.modelData.startTicks)
                            }
                        }
                    }
                }

                // Cast strip
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing
                    visible: root.vm.cast.length > 0

                    Kirigami.Heading {
                        text: qsTr("Cast & Crew")
                        level: 3
                    }

                    ListView {
                        Layout.fillWidth: true
                        implicitHeight: 168
                        orientation: ListView.Horizontal
                        spacing: Kirigami.Units.mediumSpacing
                        clip: true
                        model: root.vm.cast

                        delegate: ColumnLayout {
                            id: castDelegate
                            required property var modelData
                            width: 108
                            spacing: 4

                            Rectangle {
                                Layout.preferredWidth: 96
                                Layout.preferredHeight: 96
                                Layout.alignment: Qt.AlignHCenter
                                radius: 48
                                clip: true
                                Kirigami.Theme.colorSet: Kirigami.Theme.Button
                                color: Kirigami.Theme.backgroundColor

                                Kirigami.Icon {
                                    anchors.centerIn: parent
                                    source: "user-identity"
                                    implicitWidth: 36
                                    implicitHeight: 36
                                    opacity: 0.4
                                    visible: castImg.status !== Image.Ready
                                }

                                Image {
                                    id: castImg
                                    anchors.fill: parent
                                    source: castDelegate.modelData.imageUrl
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                    cache: false
                                }
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: castDelegate.modelData.name
                                elide: Text.ElideRight
                                font.weight: Font.Medium
                            }

                            Controls.Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: castDelegate.modelData.role
                                elide: Text.ElideRight
                                opacity: 0.7
                                visible: castDelegate.modelData.role.length > 0
                            }
                        }
                    }
                }
            }

            Item { implicitHeight: Kirigami.Units.largeSpacing * 2 }
        }
    }
}
