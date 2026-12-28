import QtQuick

// A focusable button; "value" turns it into a settings row.
Rectangle {
    id: root
    property string text
    property string value
    property bool centered: value === ""
    signal clicked()

    implicitWidth: label.implicitWidth + 64 * Theme.u
    implicitHeight: 76 * Theme.u
    radius: 12 * Theme.u
    color: activeFocus ? Theme.accent : Theme.surface
    opacity: enabled ? 1 : 0.45
    activeFocusOnTab: true

    Keys.onReturnPressed: clicked()

    Text {
        id: label
        anchors { left: parent.left; right: valueLabel.left; verticalCenter: parent.verticalCenter; margins: 28 * Theme.u }
        horizontalAlignment: root.centered ? Text.AlignHCenter : Text.AlignLeft
        text: root.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.pixelSize: Theme.body
        color: root.activeFocus ? Theme.accentText : Theme.text
    }
    Text {
        id: valueLabel
        anchors { right: parent.right; verticalCenter: parent.verticalCenter; rightMargin: root.value ? 28 * Theme.u : 0 }
        width: Math.min(implicitWidth, root.width * 0.6)
        text: root.value
        textFormat: Text.PlainText
        elide: Text.ElideMiddle
        font.pixelSize: Theme.body
        color: root.activeFocus ? Theme.accentText : Theme.muted
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: input.pointerActive
        onPositionChanged: root.forceActiveFocus()
        onClicked: { root.forceActiveFocus(); root.clicked() }
    }
}
