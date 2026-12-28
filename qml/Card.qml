import QtQuick

// Artwork with a caption. The view it lives in decides which card is selected.
Item {
    id: root
    property var item: ({})
    property bool selected: false
    property bool wide: true
    property bool showSeries: true // off inside a season, where it's obvious
    signal hovered()
    signal clicked()

    readonly property real gap: 14 * Theme.u
    readonly property string art: (wide ? item.wide : item.poster) || ""
    readonly property bool episode: item.type === "Episode"

    Rectangle {
        id: frame
        x: root.gap; y: root.gap
        width: root.width - 2 * root.gap
        height: root.wide ? width * 9 / 16 : width * 3 / 2
        color: Theme.surface

        Image {
            id: image
            anchors.fill: parent
            source: root.art ? client.imageUrl(root.art, Math.round(width), Math.round(height)) : ""
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            opacity: status === Image.Ready ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: 150 } }
        }
        Image {
            anchors.centerIn: parent
            visible: root.item.id !== undefined && image.status !== Image.Ready
            source: root.item.isFolder ? "icons/folder.svg" : "icons/film.svg"
            width: 88 * Theme.u; height: width
            sourceSize: Qt.size(width, height)
            opacity: 0.35
        }
        Rectangle { // watched, or number of unwatched videos
            readonly property int remaining: root.item.unplayed || 0
            visible: root.item.played === true || remaining > 0
            anchors { top: parent.top; right: parent.right; margins: 10 * Theme.u }
            width: Math.max(height, badge.implicitWidth + 18 * Theme.u); height: 38 * Theme.u
            radius: 8 * Theme.u
            color: "#cc101418"
            Text {
                id: badge
                anchors.centerIn: parent
                visible: parent.remaining > 0
                text: parent.remaining > 0 ? parent.remaining : ""
                font.pixelSize: Theme.small
                color: Theme.text
            }
            Image {
                anchors.centerIn: parent
                visible: parent.remaining === 0
                source: "icons/check.svg"
                width: 26 * Theme.u; height: width
                sourceSize: Qt.size(width, height)
            }
        }
        Rectangle { // resume position
            visible: (root.item.progress || 0) > 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 9 * Theme.u
            color: "#b3101418"
            Rectangle {
                width: parent.width * (root.item.progress || 0); height: parent.height
                color: Theme.accent
            }
        }
        Rectangle { // focus outline
            anchors.fill: parent
            anchors.margins: -border.width
            visible: root.selected
            color: "transparent"
            border { width: Math.max(2, 6 * Theme.u); color: Theme.accent }
        }
    }
    Column {
        anchors { left: frame.left; right: frame.right; top: frame.bottom; topMargin: 12 * Theme.u }
        Text {
            width: parent.width
            text: (root.episode && root.showSeries ? root.item.seriesName : root.item.name) || root.item.name || ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.pixelSize: Theme.small
            color: root.selected ? Theme.accent : Theme.text
        }
        Text {
            width: parent.width
            text: root.episode ? [root.item.episodeCode, root.showSeries ? root.item.name : ""].filter(s => s).join(" · ") : (root.item.year || "")
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.pixelSize: Theme.small * 0.9
            color: Theme.muted
        }
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: input.pointerActive
        onPositionChanged: root.hovered()
        onClicked: { root.hovered(); root.clicked() }
    }
}
