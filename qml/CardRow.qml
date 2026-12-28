import QtQuick

// A titled, horizontally scrolling row on the home page.
FocusScope {
    id: root
    property string title
    property alias model: list.model
    readonly property alias count: list.count
    readonly property real cardWidth: 400 * Theme.u
    signal activated(var item)

    width: parent ? parent.width : 0
    height: visible ? list.y + list.height : 0

    Text {
        id: heading
        x: Theme.margin
        text: root.title
        font { pixelSize: Theme.heading; weight: Font.DemiBold }
        color: Theme.text
    }
    ListView {
        id: list
        anchors { top: heading.bottom; topMargin: 6 * Theme.u; left: parent.left; right: parent.right }
        height: Math.round((root.cardWidth - 28 * Theme.u) * 9 / 16 + 112 * Theme.u)
        leftMargin: Theme.margin - 14 * Theme.u
        rightMargin: leftMargin
        orientation: ListView.Horizontal
        focus: true
        highlightFollowsCurrentItem: false
        keyNavigationEnabled: false
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: width
        // An air mouse can't flick easily, but the wheel and dragging still work.
        onCountChanged: {
            if (count > 0 && currentIndex < 0) currentIndex = 0
            else if (count > 0 && currentIndex >= count) currentIndex = count - 1
        }

        function moveTo(i) {
            if (i < 0 || i >= count) return
            currentIndex = i
            const max = Math.max(-leftMargin, count * root.cardWidth + rightMargin - width)
            scroll.stop()
            scroll.to = Math.max(-leftMargin, Math.min(i * root.cardWidth - (width - root.cardWidth) / 2, max))
            scroll.start()
        }
        NumberAnimation { id: scroll; target: list; property: "contentX"; duration: 160; easing.type: Easing.OutCubic }

        Keys.onLeftPressed: moveTo(currentIndex - 1)
        Keys.onRightPressed: moveTo(currentIndex + 1)
        Keys.onReturnPressed: if (currentItem && currentItem.item.id) root.activated(currentItem.item)

        delegate: Card {
            required property int index
            required item
            width: root.cardWidth
            height: ListView.view.height
            selected: list.activeFocus && list.currentIndex === index
            onHovered: { list.currentIndex = index; list.forceActiveFocus() }
            onClicked: root.activated(item)
            function prepare() { if (item.isFolder && !art) list.model.findThumbnail(index) }
            onItemChanged: prepare()
            Component.onCompleted: prepare()
        }
    }
}
