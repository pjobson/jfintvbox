import QtQuick

// The grid shared by the folder and video pages. Keys that lead out of the
// grid are left for the page to handle.
GridView {
    id: root
    property int columns: wide ? 4 : 7
    property bool wide: true
    property bool showSeries: true
    signal activated(var item)
    signal leaveRight()

    readonly property var currentCard: count > 0 && currentItem ? currentItem.item : null

    function reveal(index, animate) {
        const y = Math.floor(index / columns) * cellHeight + originY - (height - cellHeight) / 2
        const target = Math.max(originY, Math.min(y, originY + Math.max(0, contentHeight - height)))
        scroll.stop()
        if (animate) {
            scroll.to = target
            scroll.start()
        } else {
            contentY = target
        }
    }
    function moveTo(index, animate) {
        currentIndex = Math.max(0, Math.min(index, count - 1))
        model.ensure(currentIndex)
        reveal(currentIndex, animate)
    }

    focus: true
    clip: true
    cellWidth: Math.floor(width / columns)
    cellHeight: Math.round((cellWidth - 28 * Theme.u) * (wide ? 9 / 16 : 3 / 2) + 112 * Theme.u)
    highlightFollowsCurrentItem: false
    keyNavigationEnabled: false
    cacheBuffer: cellHeight
    boundsBehavior: Flickable.StopAtBounds
    onCountChanged: if (currentIndex < 0 && count > 0) currentIndex = 0

    NumberAnimation { id: scroll; target: root; property: "contentY"; duration: 160; easing.type: Easing.OutCubic }

    Keys.onPressed: event => {
        const column = currentIndex % columns
        const lastRow = Math.floor((count - 1) / columns)
        switch (event.key) {
        case Qt.Key_Left:
            if (column > 0) moveTo(currentIndex - 1, true)
            break
        case Qt.Key_Right:
            if (column < columns - 1 && currentIndex < count - 1) moveTo(currentIndex + 1, true)
            else if (!event.isAutoRepeat) leaveRight()
            break
        case Qt.Key_Up:
            if (currentIndex < columns) {
                // Holding Up stops at the top row.
                event.accepted = event.isAutoRepeat
                return
            }
            moveTo(currentIndex - columns, true)
            break
        case Qt.Key_Down:
            if (Math.floor(currentIndex / columns) < lastRow) moveTo(currentIndex + columns, true)
            break
        case Qt.Key_Return:
            if (currentCard && currentCard.id) activated(currentCard)
            break
        default:
            return
        }
        event.accepted = true
    }

    delegate: Card {
        id: card
        required property int index
        required item
        width: root.cellWidth
        height: root.cellHeight
        wide: root.wide
        showSeries: root.showSeries
        selected: root.activeFocus && root.currentIndex === index
        onHovered: { root.currentIndex = index; root.forceActiveFocus() }
        onClicked: if (item.id) root.activated(item)

        function prepare() {
            if (!item.id) root.model.ensure(index)
            else if (item.isFolder && !art) root.model.findThumbnail(index)
        }
        onItemChanged: prepare()
        Component.onCompleted: prepare()
    }
}
