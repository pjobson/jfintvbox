import QtQuick
import JFinTVBox.Core

// Continue Watching and Recently Added.
FocusScope {
    id: root
    property bool resumable: false
    signal openFolder(var item)
    signal play(var item)
    signal leaveUp()
    readonly property var api: client

    Keys.onUpPressed: leaveUp()
    Keys.onReturnPressed: if (videos.error) videos.reload()

    ItemsModel {
        id: videos
        client: root.api
        Component.onCompleted: root.resumable ? loadContinueWatching() : loadRecentlyAdded()
    }
    Connections {
        target: client
        function onItemChanged() { videos.reload() }
        function onItemDeleted() { videos.reload() }
    }
    Text {
        id: heading
        x: Theme.margin
        height: 70 * Theme.u
        verticalAlignment: Text.AlignVCenter
        text: root.resumable ? qsTr("Continue Watching") : qsTr("Recently Added")
        font { pixelSize: Theme.heading; weight: Font.DemiBold }
        color: Theme.text
    }
    CardGrid {
        anchors { top: heading.bottom; left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Theme.margin - 14 * Theme.u; rightMargin: Theme.margin - 14 * Theme.u }
        model: videos
        onActivated: item => root.play(item)
    }
    StatusText {
        anchors.centerIn: parent
        width: 1200 * Theme.u
        visible: videos.count === 0
        text: !videos.ready ? qsTr("Loading…")
            : videos.error ? videos.error + "\n" + qsTr("Press OK to try again.")
            : root.resumable ? qsTr("Videos you stop halfway will show up here.") : qsTr("There are no videos on this server yet.")
    }
}
