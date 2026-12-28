import QtQuick

FocusScope {
    id: root
    property string page: "home"
    readonly property var pages: [
        { id: "home", title: qsTr("Home") }, { id: "media", title: qsTr("Media") },
        { id: "continue", title: qsTr("Continue Watching") }, { id: "recent", title: qsTr("Recently Added") },
        { id: "search", title: qsTr("Search") }, { id: "settings", title: qsTr("Settings") }]
    property int index: 0
    signal activated(string page)
    signal leaveDown()

    height: 116 * Theme.u
    onActiveFocusChanged: if (activeFocus && !input.pointerActive) index = pages.findIndex(p => p.id === page)

    Keys.onLeftPressed: index = Math.max(0, index - 1)
    Keys.onRightPressed: index = Math.min(pages.length - 1, index + 1)
    Keys.onDownPressed: leaveDown()
    Keys.onReturnPressed: activated(pages[index].id)

    Row {
        x: Theme.margin - 26 * Theme.u
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8 * Theme.u
        Repeater {
            model: root.pages
            Rectangle {
                id: tab
                required property var modelData
                required property int index
                readonly property bool selected: root.activeFocus && root.index === index
                readonly property bool open: root.page === modelData.id
                width: label.implicitWidth + 52 * Theme.u
                height: 64 * Theme.u
                radius: 12 * Theme.u
                color: selected ? Theme.accent : "transparent"
                Text {
                    id: label
                    anchors.centerIn: parent
                    text: tab.modelData.title
                    font { pixelSize: Theme.body; weight: tab.open ? Font.Bold : Font.Normal }
                    color: tab.selected ? Theme.accentText : tab.open ? Theme.text : Theme.muted
                }
                Rectangle {
                    visible: tab.open && !tab.selected
                    anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
                    width: label.implicitWidth; height: 4 * Theme.u
                    color: Theme.accent
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: input.pointerActive
                    onPositionChanged: { root.forceActiveFocus(); root.index = tab.index }
                    onClicked: { root.index = tab.index; root.activated(tab.modelData.id) }
                }
            }
        }
    }
    Text {
        id: clock
        anchors { right: parent.right; rightMargin: Theme.margin; verticalCenter: parent.verticalCenter }
        font.pixelSize: Theme.body
        color: Theme.muted
        function tick() { text = Qt.formatTime(new Date(), clockFormat.format) }
        Component.onCompleted: tick()
        Connections { target: clockFormat; function onChanged() { clock.tick() } }
        Timer { interval: 5000; running: true; repeat: true; onTriggered: clock.tick() }
    }
}
