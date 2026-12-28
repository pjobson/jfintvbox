import QtQuick
import QtQuick.Controls.Basic
import JFinTVBox.Core

// The Media page: the libraries, or the contents of one folder.
FocusScope {
    id: root
    property var folder: null // null: list the libraries
    property string path      // names of the folders above, for the heading
    property var dialog
    readonly property var savedSort: settings.folderSort(folder ? folder.id : "")
    property string sortBy: savedSort.sortBy
    property bool descending: savedSort.descending
    signal openFolder(var item)
    signal play(var item)
    signal leaveUp()

    readonly property bool numbered: folder !== null && (folder.type === "Series" || folder.type === "Season")
    readonly property bool sortable: folder !== null && !numbered
    readonly property bool lettered: sortable && sortBy === "SortName" && itemsModel.count > 0
    readonly property var api: client

    function load() {
        if (folder) itemsModel.loadFolder(folder, sortBy, descending)
        else itemsModel.loadLibraries()
    }
    function sort(by, desc) {
        if (by === sortBy && desc === descending) return
        sortBy = by
        descending = desc
        settings.setFolderSort(folder.id, by, desc)
        load()
    }

    Keys.onUpPressed: {
        if (sortable && !sortBar.activeFocus) sortBar.forceActiveFocus()
        else leaveUp()
    }
    // Something inside the folder may have been watched meanwhile.
    StackView.onActivated: if (grid.currentCard && grid.currentCard.id) itemsModel.refreshItem(grid.currentCard.id)
    Keys.onReturnPressed: if (itemsModel.error) itemsModel.reload()

    ItemsModel {
        id: itemsModel
        client: root.api
        Component.onCompleted: root.load()
        onLetterFound: row => { grid.moveTo(row, false); grid.forceActiveFocus() }
    }
    Connections {
        target: client
        function onItemChanged(id) { itemsModel.refreshItem(id) }
        function onItemDeleted(id) { itemsModel.removeItem(id) }
    }

    Item {
        id: header
        anchors { left: parent.left; right: parent.right; leftMargin: Theme.margin; rightMargin: Theme.margin }
        height: 70 * Theme.u
        Text {
            anchors { left: parent.left; right: sortBar.left; rightMargin: 30 * Theme.u; verticalCenter: parent.verticalCenter }
            text: root.path || qsTr("Media")
            textFormat: Text.PlainText
            elide: Text.ElideLeft
            font { pixelSize: Theme.heading; weight: Font.DemiBold }
            color: Theme.text
        }
        FocusScope {
            id: sortBar
            anchors { right: position.left; rightMargin: position.visible ? 30 * Theme.u : 0; verticalCenter: parent.verticalCenter }
            visible: root.sortable
            width: visible ? buttons.width : 0
            height: buttons.height
            Keys.onDownPressed: grid.forceActiveFocus()
            Row {
                id: buttons
                spacing: 14 * Theme.u
                TvButton {
                    id: sortButton
                    focus: true
                    height: 56 * Theme.u
                    text: qsTr("Sort: %1").arg(Sorting.name(root.sortBy))
                    Keys.onRightPressed: orderButton.forceActiveFocus()
                    onClicked: root.dialog.open(qsTr("Sort by"), Sorting.names, Sorting.keys.indexOf(root.sortBy),
                                                i => root.sort(Sorting.keys[i], root.descending))
                }
                TvButton {
                    id: orderButton
                    height: 56 * Theme.u
                    text: Sorting.order(root.descending)
                    Keys.onLeftPressed: sortButton.forceActiveFocus()
                    onClicked: root.sort(root.sortBy, !root.descending)
                }
            }
        }
        Text {
            id: position
            anchors { right: parent.right; verticalCenter: parent.verticalCenter }
            visible: itemsModel.count > 0
            text: qsTr("%1 of %2").arg(grid.currentIndex + 1).arg(itemsModel.count)
            font.pixelSize: Theme.small
            color: Theme.muted
        }
    }
    CardGrid {
        id: grid
        anchors { top: header.bottom; left: parent.left; leftMargin: Theme.margin - 14 * Theme.u; right: rail.left; rightMargin: 16 * Theme.u; bottom: parent.bottom }
        model: itemsModel
        showSeries: !root.numbered
        wide: !root.folder || !(["movies", "tvshows", "boxsets"].includes(root.folder.collectionType)
                                || ["Series", "BoxSet"].includes(root.folder.type))
        onActivated: item => item.isFolder ? root.openFolder(item) : root.play(item)
        onLeaveRight: if (root.lettered) rail.forceActiveFocus()
    }
    LetterRail {
        id: rail
        anchors { right: parent.right; rightMargin: 24 * Theme.u; top: header.bottom; bottom: parent.bottom; bottomMargin: 20 * Theme.u }
        visible: root.lettered
        descending: root.descending
        current: grid.currentCard && grid.currentCard.letter || "#"
        onPicked: letter => itemsModel.findLetter(letter)
        onLeave: grid.forceActiveFocus()
    }
    StatusText {
        anchors.centerIn: parent
        width: 1200 * Theme.u
        visible: itemsModel.count === 0
        text: !itemsModel.ready ? qsTr("Loading…")
            : itemsModel.error ? itemsModel.error + "\n" + qsTr("Press OK to try again.") : qsTr("This folder has no videos.")
    }
}
