import QtQuick

// The # A B C ... selector.
Item {
    id: root
    property bool descending: false
    readonly property var letters: {
        const l = ["#"].concat(Array.from({ length: 26 }, (_, i) => String.fromCharCode(65 + i)))
        return descending ? l.reverse() : l
    }
    property string current: "#" // the letter of the selected card
    property int index: 0
    signal picked(string letter)
    signal leave()

    width: 64 * Theme.u
    onActiveFocusChanged: if (activeFocus && !input.pointerActive) index = Math.max(0, letters.indexOf(current))

    Keys.onPressed: event => {
        switch (event.key) {
        case Qt.Key_Up: index = Math.max(0, index - 1); break
        case Qt.Key_Down: index = Math.min(letters.length - 1, index + 1); break
        case Qt.Key_Return: picked(letters[index]); break
        case Qt.Key_Left: leave(); break
        case Qt.Key_Right: break
        default: return
        }
        event.accepted = true
    }

    Column {
        anchors.fill: parent
        Repeater {
            model: root.letters
            Rectangle {
                id: cell
                required property string modelData
                required property int index
                readonly property bool selected: root.activeFocus && root.index === index
                width: root.width
                height: root.height / root.letters.length
                radius: 6 * Theme.u
                color: selected ? Theme.accent : "transparent"
                Text {
                    anchors.centerIn: parent
                    text: cell.modelData
                    font { pixelSize: Math.min(Theme.small, cell.height * 0.8); weight: cell.modelData === root.current ? Font.Bold : Font.Normal }
                    color: cell.selected ? Theme.accentText : cell.modelData === root.current ? Theme.accent : Theme.muted
                }
                MouseArea {
                    anchors.fill: parent
                    hoverEnabled: input.pointerActive
                    onPositionChanged: { root.forceActiveFocus(); root.index = cell.index }
                    onClicked: { root.index = cell.index; root.picked(cell.modelData) }
                }
            }
        }
    }
}
