import QtQuick
import JFinTVBox.Core

FocusScope {
    id: root
    signal openFolder(var item)
    signal play(var item)
    signal leaveUp()

    readonly property var rows: [libraries, watching, recent]
    readonly property bool empty: rows.every(r => r.count === 0)

    function step(from, direction) {
        for (let i = from + direction; i >= 0 && i < rows.length; i += direction) {
            if (rows[i].count > 0) {
                rows[i].forceActiveFocus()
                return true
            }
        }
        return false
    }
    function show(row) {
        scroll.to = Math.max(0, Math.min(row.y - (flick.height - row.height) / 2, flick.contentHeight - flick.height))
        scroll.restart()
    }

    Keys.onUpPressed: event => { if (!step(rows.findIndex(r => r.activeFocus), -1) && !event.isAutoRepeat) leaveUp() }
    Keys.onDownPressed: step(rows.findIndex(r => r.activeFocus), 1)
    Keys.onReturnPressed: if (empty) reload()

    function reload() { libraryModel.reload(); watchingModel.reload(); recentModel.reload() }

    ItemsModel { id: libraryModel; client: root.api; Component.onCompleted: loadLibraries() }
    ItemsModel { id: watchingModel; client: root.api; Component.onCompleted: loadContinueWatching() }
    ItemsModel { id: recentModel; client: root.api; Component.onCompleted: loadRecentlyAdded() }
    readonly property var api: client

    Connections {
        target: client
        function onItemChanged() { watchingModel.reload(); recentModel.reload() }
        function onItemDeleted() { watchingModel.reload(); recentModel.reload() }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height + 40 * Theme.u
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // A row appeared or vanished: keep the focused one in sight.
        onContentHeightChanged: {
            const row = root.rows.find(r => r.activeFocus)
            if (row) Qt.callLater(root.show, row)
        }
        NumberAnimation { id: scroll; target: flick; property: "contentY"; duration: 180; easing.type: Easing.OutCubic }
        Column {
            id: column
            width: parent.width
            spacing: 22 * Theme.u
            CardRow {
                id: libraries
                focus: true
                visible: count > 0
                title: qsTr("My Media")
                model: libraryModel
                onActivated: item => root.openFolder(item)
                onActiveFocusChanged: if (activeFocus && !input.pointerActive) root.show(this)
            }
            CardRow {
                id: watching
                visible: count > 0
                title: qsTr("Continue Watching")
                model: watchingModel
                onActivated: item => root.play(item)
                onActiveFocusChanged: if (activeFocus && !input.pointerActive) root.show(this)
                // The last entry was finished: don't leave focus on a hidden row.
                onCountChanged: if (count === 0 && activeFocus) libraries.forceActiveFocus()
            }
            CardRow {
                id: recent
                visible: count > 0
                title: qsTr("Recently Added")
                model: recentModel
                onActivated: item => root.play(item)
                onActiveFocusChanged: if (activeFocus && !input.pointerActive) root.show(this)
            }
        }
    }
    StatusText {
        anchors.centerIn: parent
        width: 1200 * Theme.u
        visible: root.empty
        text: !libraryModel.ready ? qsTr("Loading…")
            : libraryModel.error ? libraryModel.error + "\n" + qsTr("Press OK to try again.") : qsTr("There are no videos on this server yet.")
    }
}
