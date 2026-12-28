import QtQuick
import JFinTVBox

FocusScope {
    id: root
    property var dialog
    property string message
    property bool interrupted: false // playback is over or failed
    signal closed()

    // "" hidden, "bar" seek bar only, "buttons" full controls
    property string controls: ""
    property int button: 1
    property real pendingSeek: -1
    property int countdown: -1
    property string deleting: "" // id of the item being deleted
    readonly property real shownPosition: pendingSeek >= 0 ? pendingSeek : mpv.position
    readonly property real length: mpv.duration > 0 ? mpv.duration : (session.item.runtime || 0)

    readonly property string title: [session.item.seriesName, session.item.episodeCode, session.item.name].filter(s => s).join(" · ")

    readonly property var buttons: [
        { id: "restart", icon: "restart", title: qsTr("Start over"), on: true },
        { id: "pause", icon: mpv.paused ? "play" : "pause", title: mpv.paused ? qsTr("Play") : qsTr("Pause"), on: true },
        { id: "next", icon: "next", title: qsTr("Next episode"), on: session.nextItem.id !== undefined },
        { id: "audio", icon: "audio", title: qsTr("Audio"), on: true },
        { id: "subtitles", icon: "subtitles", title: qsTr("Subtitles"), on: true },
        { id: "delete", icon: "delete", title: qsTr("Delete"), on: session.canDelete }]

    function open(item, start) {
        message = ""
        deleting = ""
        interrupted = false
        countdown = -1
        pendingSeek = -1
        controls = ""
        session.open(item, start)
        forceActiveFocus()
    }
    // Ends playback and tells the server where the user stopped.
    function finish() {
        const at = shownPosition
        progress.stop()
        mpv.stop()
        if (!interrupted) session.stopped(at)
        interrupted = true
    }
    function leave() {
        finish()
        closed()
    }
    function showControls(kind) {
        controls = kind
        hide.restart()
    }
    function seekBy(direction, repeat) {
        if (!mpv.loaded || length <= 0) return
        // Holding the key down speeds up.
        seekTimer.presses = repeat ? seekTimer.presses + 1 : 0
        const step = seekTimer.presses > 40 ? 60 : seekTimer.presses > 12 ? 30 : 10
        pendingSeek = Math.max(0, Math.min(shownPosition + direction * step, length - 2))
        seekTimer.restart()
        showControls(controls === "buttons" ? "bar" : controls || "bar")
    }
    function seekTo(seconds) {
        if (!mpv.loaded) return
        pendingSeek = -1
        mpv.seek(seconds)
        session.progress(seconds, mpv.paused)
    }
    function togglePause() {
        if (mpv.loaded) mpv.paused = !mpv.paused
    }
    function moveButton(direction) {
        let i = button + direction
        while (i >= 0 && i < buttons.length && !buttons[i].on) i += direction
        if (i >= 0 && i < buttons.length) button = i
        hide.restart()
    }
    function playNext() {
        const next = session.nextItem
        if (next.id === undefined) return
        finish()
        open(next, 0)
    }
    function pickAudio() {
        const fromServer = session.transcoding
        const tracks = fromServer ? session.serverAudio : mpv.audioTracks
        if (!tracks.length) return
        dialog.open(qsTr("Audio"), tracks.map(t => t.title), tracks.findIndex(t => t.selected), i => {
            if (fromServer) session.reopen(shownPosition, tracks[i].id, false)
            else mpv.setAudioTrack(tracks[i].id)
        })
    }
    function pickSubtitles() {
        const tracks = mpv.subtitleTracks
        dialog.open(qsTr("Subtitles"), [qsTr("Off")].concat(tracks.map(t => t.title)), tracks.findIndex(t => t.selected) + 1,
                    i => mpv.setSubtitleTrack(i === 0 ? 0 : tracks[i - 1].id))
    }
    function askDelete() {
        const id = session.item.id, wasPaused = mpv.paused
        const resume = () => { if (!wasPaused) mpv.paused = false }
        mpv.paused = true
        // The first choice is the preselected one.
        dialog.open(qsTr("Permanently delete this video?") + "\n" + title, [qsTr("Delete"), qsTr("Keep")], -1, i => {
            if (i !== 0 || session.item.id !== id) {
                resume()
                return
            }
            // Deleted as soon as the server knows that playback has stopped.
            deleting = id
            controls = ""
            finish()
        }, resume)
    }
    function press(id) {
        hide.restart()
        switch (id) {
        case "restart": seekTo(0); break
        case "pause": togglePause(); break
        case "next": playNext(); break
        case "audio": pickAudio(); break
        case "subtitles": pickSubtitles(); break
        case "delete": askDelete(); break
        }
    }
    function formatTime(s) {
        s = Math.max(0, Math.floor(s))
        const h = Math.floor(s / 3600), m = Math.floor(s / 60) % 60, two = n => String(n).padStart(2, "0")
        return h ? h + ":" + two(m) + ":" + two(s % 60) : m + ":" + two(s % 60)
    }

    Keys.onPressed: event => {
        event.accepted = true
        const key = event.key
        if (deleting) return
        if (countdown >= 0) {
            if (key === Qt.Key_Return) playNext()
            else if (key === Qt.Key_Escape) leave()
            return
        }
        if (key === Qt.Key_Escape) {
            if (controls && !message) controls = ""
            else leave()
            return
        }
        if (message) {
            if (key === Qt.Key_Return) leave()
            return
        }
        if (controls === "buttons") {
            switch (key) {
            case Qt.Key_Left: moveButton(-1); break
            case Qt.Key_Right: moveButton(1); break
            case Qt.Key_Up: showControls("bar"); break
            case Qt.Key_Return: press(buttons[button].id); break
            }
            return
        }
        switch (key) {
        case Qt.Key_Left: seekBy(-1, event.isAutoRepeat); break
        case Qt.Key_Right: seekBy(1, event.isAutoRepeat); break
        case Qt.Key_Up: showControls("bar"); break
        case Qt.Key_Down: button = 1; showControls("buttons"); break
        case Qt.Key_Return:
            togglePause()
            showControls("bar")
        }
    }

    Connections {
        target: session
        function onReady(stream) {
            mpv.load(stream, { hardwareDecoding: settings.hardwareDecoding, subtitles: settings.subtitlesEnabled, subtitleSize: settings.subtitleSize })
        }
        function onFailed(text) { root.message = text; root.interrupted = true }
        function onIdle() { if (root.deleting) client.deleteItem(root.deleting) }
    }
    Connections {
        target: client
        function onItemDeleted(id) { if (id === root.deleting) root.closed() }
        function onDeleteFailed(text) { root.deleting = ""; root.message = text }
    }
    Connections {
        target: input
        function onActivity() { if (root.controls) hide.restart() }
        function onPointerActiveChanged() { if (input.pointerActive && !root.message && !root.deleting && root.countdown < 0) root.showControls("buttons") }
    }
    Binding { target: inhibitor; property: "active"; value: root.visible && mpv.loaded && !mpv.paused }

    Timer { id: hide; interval: 5000; onTriggered: if (mpv.paused || root.dialog.visible) restart(); else root.controls = "" }
    Timer { id: seekTimer; property int presses: 0; interval: 400; onTriggered: root.seekTo(root.pendingSeek) }
    Timer { id: progress; interval: 10000; repeat: true; onTriggered: session.progress(mpv.position, mpv.paused) }
    Timer {
        interval: 1000
        repeat: true
        running: root.countdown >= 0
        onTriggered: if (root.countdown > 0) root.countdown--; else root.playNext()
    }

    Rectangle { anchors.fill: parent; color: "black" }
    MpvItem {
        id: mpv
        anchors.fill: parent
        onLoadedChanged: {
            if (!loaded) return
            session.started(position)
            progress.restart()
        }
        onPausedChanged: if (loaded) session.progress(position, paused)
        function ended() {
            progress.stop()
            root.controls = ""
            // A dropped connection looks like the end of the file.
            if (root.length > 0 && position < root.length * 0.95 - 5) {
                session.stopped(position)
                root.interrupted = true
                root.message = qsTr("The connection to the server was lost.")
                return
            }
            session.stopped(root.length || position)
            root.interrupted = true
            if (session.nextItem.id !== undefined && settings.autoplayNext) root.countdown = 8
            else root.leave()
        }
        onFinished: ended()
        onFailed: text => {
            progress.stop()
            // Trouble in the last moments is no reason to start over.
            if (root.length > 60 && position > root.length - 5) {
                ended()
                return
            }
            // What can't be played as is may still play when converted.
            if (!session.transcoding) {
                session.reopen(root.shownPosition, -1, true)
                return
            }
            session.stopped(root.shownPosition)
            root.interrupted = true
            root.message = qsTr("This video can't be played (%1).").arg(text)
        }
    }
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        onClicked: {
            if (root.deleting) return
            if (root.message) root.leave()
            else if (root.countdown < 0) { root.togglePause(); root.showControls("buttons") }
        }
    }

    Rectangle { // keeps messages readable over a bright picture
        anchors.fill: parent
        visible: root.message !== "" || root.countdown >= 0
        color: "#cc000000"
    }
    StatusText {
        anchors.centerIn: parent
        width: 1200 * Theme.u
        visible: text !== ""
        style: Text.Outline
        styleColor: "#c0000000"
        color: Theme.text
        text: root.message ? root.message + "\n" + qsTr("Press OK to go back.")
            : root.deleting ? qsTr("Deleting…") : root.countdown >= 0 ? "" : !mpv.loaded ? qsTr("Loading…") : mpv.buffering ? qsTr("Buffering…") : ""
    }

    Rectangle { // controls
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 400 * Theme.u
        visible: opacity > 0
        opacity: root.controls && root.countdown < 0 && !root.message ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 120 } }
        gradient: Gradient {
            GradientStop { position: 0; color: "transparent" }
            GradientStop { position: 0.45; color: "#c0000000" }
            GradientStop { position: 1; color: "#f0000000" }
        }

        Column {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.margin; bottomMargin: 48 * Theme.u }
            spacing: 18 * Theme.u
            Text {
                width: parent.width
                text: root.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font { pixelSize: Theme.heading; weight: Font.DemiBold }
                color: Theme.text
            }
            Item {
                width: parent.width; height: 30 * Theme.u
                Rectangle {
                    id: track
                    anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
                    height: (root.controls === "bar" ? 16 : 8) * Theme.u
                    radius: height / 2
                    color: "#59ffffff"
                    Rectangle {
                        width: root.length > 0 ? parent.width * Math.min(1, root.shownPosition / root.length) : 0
                        height: parent.height
                        radius: height / 2
                        color: Theme.accent
                    }
                }
                MouseArea {
                    anchors { fill: parent; margins: -12 * Theme.u }
                    onClicked: mouse => root.seekTo(Math.max(0, Math.min(1, (mouse.x - 12 * Theme.u) / track.width)) * root.length)
                }
            }
            Item {
                width: parent.width; height: 76 * Theme.u
                Row {
                    spacing: 14 * Theme.u
                    Repeater {
                        // Fixed length, so toggling pause doesn't rebuild the row.
                        model: 6
                        Rectangle {
                            id: control
                            required property int index
                            readonly property var info: root.buttons[index]
                            readonly property bool current: root.controls === "buttons" && root.button === index
                            visible: info.on
                            width: current ? 64 * Theme.u + caption.implicitWidth + 32 * Theme.u : 76 * Theme.u
                            height: 76 * Theme.u
                            radius: 12 * Theme.u
                            color: current ? "#ffffff" : "#33ffffff"
                            Image {
                                id: glyph
                                x: 16 * Theme.u
                                anchors.verticalCenter: parent.verticalCenter
                                width: 44 * Theme.u; height: width
                                sourceSize: Qt.size(width, height)
                                source: "icons/" + control.info.icon + ".svg"
                                visible: !control.current
                            }
                            Text {
                                id: caption
                                anchors.centerIn: parent
                                visible: control.current
                                text: control.info.title
                                font { pixelSize: Theme.body; weight: Font.DemiBold }
                                color: "black"
                            }
                            MouseArea {
                                anchors.fill: parent
                                hoverEnabled: input.pointerActive
                                onPositionChanged: { root.button = control.index; root.showControls("buttons") }
                                onClicked: { root.button = control.index; root.showControls("buttons"); root.press(control.info.id) }
                            }
                        }
                    }
                }
                Text {
                    anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                    text: root.formatTime(root.shownPosition) + " / " + root.formatTime(root.length)
                    font.pixelSize: Theme.body
                    color: Theme.text
                }
            }
        }
    }

    Column { // up next
        anchors.centerIn: parent
        visible: root.countdown >= 0
        spacing: 20 * Theme.u
        StatusText { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Next episode in %1").arg(root.countdown) }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(implicitWidth, 1500 * Theme.u)
            text: [session.nextItem.episodeCode, session.nextItem.name].filter(s => s).join(" · ")
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font { pixelSize: Theme.title; weight: Font.DemiBold }
            color: Theme.text
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 60 * Theme.u
            StatusText { text: qsTr("OK: play now"); MouseArea { anchors.fill: parent; onClicked: root.playNext() } }
            StatusText { text: qsTr("Back: stop"); MouseArea { anchors.fill: parent; onClicked: root.leave() } }
        }
    }
}
