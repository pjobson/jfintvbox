import QtQuick

FocusScope {
    id: root
    property var dialog
    signal openFolder(var item)
    signal play(var item)
    signal leaveUp()
    signal quit()

    readonly property var bitrates: [0, 40, 20, 10, 8, 4, 2]
    readonly property var sizes: [75, 100, 125, 150, 200]
    function bitrateName(b) { return b ? qsTr("%1 Mbit/s").arg(b) : qsTr("Original") }
    function onOff(v) { return v ? qsTr("On") : qsTr("Off") }

    readonly property var rows: [
        { text: qsTr("Maximum quality"), value: bitrateName(settings.maxBitrate), run: () =>
            dialog.open(qsTr("Maximum quality"), bitrates.map(bitrateName), bitrates.indexOf(settings.maxBitrate), i => settings.maxBitrate = bitrates[i]) },
        { text: qsTr("Play the next episode automatically"), value: onOff(settings.autoplayNext), run: () => settings.autoplayNext = !settings.autoplayNext },
        { text: qsTr("Show subtitles"), value: onOff(settings.subtitlesEnabled), run: () => settings.subtitlesEnabled = !settings.subtitlesEnabled },
        { text: qsTr("Subtitle size"), value: settings.subtitleSize + "%", run: () =>
            dialog.open(qsTr("Subtitle size"), sizes.map(s => s + "%"), sizes.indexOf(settings.subtitleSize), i => settings.subtitleSize = sizes[i]) },
        { text: qsTr("Default sort"), value: Sorting.name(settings.sortBy), run: () =>
            dialog.open(qsTr("Default sort"), Sorting.names, Sorting.keys.indexOf(settings.sortBy), i => settings.sortBy = Sorting.keys[i]) },
        { text: qsTr("Default sort order"), value: Sorting.order(settings.sortDescending), run: () => settings.sortDescending = !settings.sortDescending },
        { text: qsTr("Hardware decoding"), value: onOff(settings.hardwareDecoding), run: () => settings.hardwareDecoding = !settings.hardwareDecoding },
        { text: qsTr("Full screen"), value: onOff(settings.fullscreen), run: () => settings.fullscreen = !settings.fullscreen },
        { text: qsTr("Sign out"), value: qsTr("%1 on %2").arg(client.userName).arg(client.serverName || client.serverUrl), run: () =>
            dialog.open(qsTr("Sign out of %1?").arg(client.serverName || client.serverUrl), [qsTr("Stay signed in"), qsTr("Sign out")], -1, i => { if (i === 1) client.logout() }) },
        { text: qsTr("Exit"), value: qsTr("Version %1").arg(Qt.application.version), run: () => root.quit() }]

    Keys.onUpPressed: leaveUp()

    ListView {
        id: list
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; leftMargin: Theme.margin; topMargin: 20 * Theme.u; bottomMargin: 20 * Theme.u }
        width: 1300 * Theme.u
        focus: true
        clip: true
        spacing: 14 * Theme.u
        // The length only: a changed value must not rebuild the rows.
        model: root.rows.length
        delegate: TvButton {
            required property int index
            width: ListView.view.width
            focus: ListView.isCurrentItem
            text: root.rows[index].text
            value: root.rows[index].value
            onActiveFocusChanged: if (activeFocus) list.currentIndex = index
            onClicked: root.rows[index].run()
        }
    }
}
