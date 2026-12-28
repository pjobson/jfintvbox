import QtQuick

// On-screen keyboard for a remote with arrows, OK and Back only. A real
// keyboard can type as well, but its Backspace means Back, as everywhere.
FocusScope {
    id: root
    property string title
    property string text
    property bool secret: false
    property var callback: null
    property Item previous: null
    property int keySet: 0 // 0 lower case, 1 upper case, 2 symbols
    property int row: 1
    property int column: 0

    readonly property var keySets: [
        ["1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm._/"],
        ["1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM._/"],
        ["1234567890", "!@#$%^&*()", "+=[]{}<>\\|", ":;'\"`~,.?/"]]
    readonly property var actions: [
        { id: "shift", title: keySet === 1 ? "abc" : "ABC" }, { id: "symbols", title: keySet === 2 ? "abc" : "#+=" },
        { id: "space", title: qsTr("Space") }, { id: "delete", title: qsTr("Delete") }, { id: "done", title: qsTr("Done") }]

    anchors.fill: parent
    visible: false

    function open(titleText, initial, isSecret, done) {
        previous = Window.window.activeFocusItem
        title = titleText
        text = initial
        secret = isSecret
        callback = done
        keySet = 0
        row = 1
        column = 0
        visible = true
        forceActiveFocus()
    }
    function close(accept) {
        visible = false
        if (previous) previous.forceActiveFocus()
        const cb = callback, value = text
        callback = null
        text = ""
        if (accept && cb) cb(value)
    }
    function press() {
        if (row < 4) {
            text += keySets[keySet][row][column]
            return
        }
        switch (actions[column].id) {
        case "shift": keySet = keySet === 1 ? 0 : 1; break
        case "symbols": keySet = keySet === 2 ? 0 : 2; break
        case "space": text += " "; break
        case "delete": text = text.slice(0, -1); break
        case "done": close(true)
        }
    }

    Keys.onPressed: event => {
        event.accepted = true
        const width = row < 4 ? 10 : 5
        switch (event.key) {
        case Qt.Key_Left: column = (column + width - 1) % width; return
        case Qt.Key_Right: column = (column + 1) % width; return
        case Qt.Key_Up:
            if (row === 4) column = column * 2
            row = Math.max(0, row - 1)
            return
        case Qt.Key_Down:
            if (row === 3) column = Math.floor(column / 2)
            row = Math.min(4, row + 1)
            return
        case Qt.Key_Return: press(); return
        case Qt.Key_Escape: close(false); return
        }
        if (event.text.length === 1 && event.text >= " " && event.text !== "\x7f") {
            text += event.text
            // Whoever types on real keys expects Enter to confirm.
            row = 4
            column = 4
        }
    }

    Rectangle { anchors.fill: parent; color: "#e6101418" }
    MouseArea { anchors.fill: parent; hoverEnabled: true }

    Column {
        anchors.centerIn: parent
        width: 1160 * Theme.u
        spacing: 12 * Theme.u

        Text { text: root.title; font { pixelSize: Theme.heading; weight: Font.DemiBold } color: Theme.text }
        Rectangle {
            width: parent.width; height: 92 * Theme.u
            radius: 12 * Theme.u
            color: Theme.surface
            border { width: Math.max(1, 3 * Theme.u); color: Theme.muted }
            Text {
                anchors { fill: parent; leftMargin: 28 * Theme.u; rightMargin: 28 * Theme.u }
                verticalAlignment: Text.AlignVCenter
                text: (root.secret ? "•".repeat(root.text.length) : root.text) + "|"
                textFormat: Text.PlainText
                elide: Text.ElideLeft
                font.pixelSize: Theme.heading
                color: Theme.text
            }
        }
        Item { width: 1; height: 8 * Theme.u }
        Repeater {
            model: 5
            Row {
                id: keyRow
                required property int index
                spacing: 12 * Theme.u
                Repeater {
                    model: keyRow.index < 4 ? 10 : 5
                    Rectangle {
                        id: key
                        required property int index
                        readonly property int keyRowIndex: keyRow.index
                        readonly property bool current: root.row === keyRowIndex && root.column === index
                        width: (1160 * Theme.u - (keyRowIndex < 4 ? 9 : 4) * 12 * Theme.u) / (keyRowIndex < 4 ? 10 : 5)
                        height: 88 * Theme.u
                        radius: 10 * Theme.u
                        color: current ? Theme.accent : Theme.surfaceHigh
                        Text {
                            anchors.centerIn: parent
                            text: key.keyRowIndex < 4 ? root.keySets[root.keySet][key.keyRowIndex][key.index] : root.actions[key.index].title
                            textFormat: Text.PlainText
                            font.pixelSize: key.keyRowIndex < 4 ? Theme.heading : Theme.body
                            color: key.current ? Theme.accentText : Theme.text
                        }
                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: input.pointerActive
                            onPositionChanged: { root.row = key.keyRowIndex; root.column = key.index }
                            onClicked: { root.row = key.keyRowIndex; root.column = key.index; root.press() }
                        }
                    }
                }
            }
        }
    }
}
