import QtQuick
import QtQuick.Controls.Basic
import JFinTVBox.Core

// Finds videos, series and folders by name.
FocusScope {
    id: root
    property string query
    property bool waiting: false // for the first results of a new search
    property var keyboard
    signal openFolder(var item)
    signal play(var item)
    signal leaveUp()
    readonly property var api: client

    function edit() {
        keyboard.open(qsTr("Search"), query, false, text => {
            query = text.trim()
            results.search(query) // also reports the end of a previous search
            waiting = results.loading
        })
    }

    // From the top row of the grid; the field handles its own.
    Keys.onUpPressed: field.forceActiveFocus()
    // Something inside a found folder may have been watched meanwhile.
    StackView.onActivated: if (grid.currentCard && grid.currentCard.id) results.refreshItem(grid.currentCard.id)

    ItemsModel {
        id: results
        client: root.api
        onLoadingChanged: {
            if (loading || !root.waiting) return
            root.waiting = false
            if (count === 0) return
            grid.moveTo(0, false)
            if (field.activeFocus) grid.forceActiveFocus()
        }
    }
    Connections {
        target: client
        function onItemChanged(id) { results.refreshItem(id) }
        function onItemDeleted(id) { results.removeItem(id) }
    }

    TvButton {
        id: field
        focus: true
        anchors { top: parent.top; topMargin: 6 * Theme.u; left: parent.left; leftMargin: Theme.margin }
        width: 1160 * Theme.u
        centered: false
        text: root.query || qsTr("Enter a name…")
        onClicked: root.edit()
        Keys.onUpPressed: event => { if (!event.isAutoRepeat) root.leaveUp() }
        Keys.onDownPressed: if (results.count > 0) grid.forceActiveFocus()
    }
    Text {
        anchors { right: parent.right; rightMargin: Theme.margin; verticalCenter: field.verticalCenter }
        visible: results.count > 0
        text: qsTr("%1 of %2").arg(grid.currentIndex + 1).arg(results.count)
        font.pixelSize: Theme.small
        color: Theme.muted
    }
    CardGrid {
        id: grid
        focus: false
        anchors { top: field.bottom; topMargin: 14 * Theme.u; left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Theme.margin - 14 * Theme.u; rightMargin: Theme.margin - 14 * Theme.u }
        model: results
        onActivated: item => item.isFolder ? root.openFolder(item) : root.play(item)
        // The last result was deleted: don't leave focus on an empty grid.
        onCountChanged: if (count === 0 && activeFocus) field.forceActiveFocus()
    }
    StatusText {
        anchors.centerIn: parent
        width: 1200 * Theme.u
        visible: results.count === 0
        text: results.loading ? qsTr("Searching…")
            : results.error ? results.error
            : root.query ? qsTr("Nothing found for “%1”.").arg(root.query) : qsTr("Search for videos, series and folders by name.")
    }
}
