import QtQuick

// A modal list of choices, the only kind of dialog in the application.
FocusScope {
    id: root
    property string title
    property var options: []
    property int selected: -1
    property var callback: null
    property var cancelled: null
    property Item previous: null

    anchors.fill: parent
    visible: false

    // chosen(index) or, if given, dismissed() is called once the dialog is gone.
    function open(titleText, optionList, selectedIndex, chosen, dismissed) {
        previous = Window.window.activeFocusItem
        title = titleText
        options = optionList
        selected = selectedIndex
        callback = chosen
        cancelled = dismissed || null
        visible = true
        list.currentIndex = Math.max(0, selectedIndex)
        list.positionViewAtIndex(list.currentIndex, ListView.Contain)
        list.forceActiveFocus()
    }
    function close(index) {
        visible = false
        if (previous) previous.forceActiveFocus()
        const cb = callback, no = cancelled
        callback = null
        cancelled = null
        if (index >= 0 && cb) cb(index)
        else if (index < 0 && no) no()
    }

    Keys.onPressed: event => {
        if (event.key === Qt.Key_Escape) close(-1)
        event.accepted = true
    }

    Rectangle { anchors.fill: parent; color: "#b3080a0c" }
    MouseArea { anchors.fill: parent; hoverEnabled: true; onClicked: root.close(-1) }

    Rectangle {
        anchors.centerIn: parent
        width: 860 * Theme.u
        height: heading.height + list.height + 108 * Theme.u
        radius: 18 * Theme.u
        color: Theme.surface
        MouseArea { anchors.fill: parent }

        Text {
            id: heading
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: 40 * Theme.u }
            text: root.title
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            maximumLineCount: 4
            elide: Text.ElideRight
            font { pixelSize: Theme.heading; weight: Font.DemiBold }
            color: Theme.text
        }
        ListView {
            id: list
            anchors { top: heading.bottom; topMargin: 28 * Theme.u; left: parent.left; right: parent.right; leftMargin: 40 * Theme.u; rightMargin: 40 * Theme.u }
            height: Math.min(contentHeight, 8 * 88 * Theme.u)
            clip: true
            focus: true
            model: root.options
            highlightMoveDuration: 100
            boundsBehavior: Flickable.StopAtBounds
            Keys.onReturnPressed: root.close(currentIndex)
            delegate: Rectangle {
                id: row
                required property string modelData
                required property int index
                readonly property bool current: ListView.isCurrentItem
                width: ListView.view.width
                height: 80 * Theme.u
                radius: 12 * Theme.u
                color: current ? Theme.accent : "transparent"
                Text {
                    anchors { left: parent.left; right: mark.left; verticalCenter: parent.verticalCenter; margins: 24 * Theme.u }
                    text: row.modelData
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.pixelSize: Theme.body
                    color: row.current ? Theme.accentText : Theme.text
                }
                Rectangle {
                    id: mark
                    anchors { right: parent.right; rightMargin: 28 * Theme.u; verticalCenter: parent.verticalCenter }
                    visible: row.index === root.selected
                    width: 16 * Theme.u; height: width; radius: width / 2
                    color: row.current ? Theme.accentText : Theme.accent
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: input.pointerActive
                    onPositionChanged: list.currentIndex = row.index
                    onClicked: root.close(row.index)
                }
            }
        }
    }
}
