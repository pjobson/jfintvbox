import QtQuick
import QtQuick.Controls.Basic

Window {
    id: window
    readonly property bool startFullscreen: settings.fullscreen && !startWindowed
    // Starting at the final size avoids a resize while the first frame is drawn.
    width: startFullscreen ? Screen.width : 1280
    height: startFullscreen ? Screen.height : 720
    visible: true
    visibility: settings.fullscreen && !startWindowed ? Window.FullScreen : Window.Windowed
    title: "JFin TV Box"
    color: Theme.background

    Binding { target: Theme; property: "u"; value: Math.max(0.3, Math.min(window.height / 1080, window.width / 1920)) }

    // --- Leaving: let the last "stopped" report reach the server first ---
    property bool quitting: false
    property bool mayClose: false // Qt.quit() closes the window first
    function quitNow() {
        mayClose = true
        Qt.quit()
    }
    function quit() {
        if (quitting) return
        quitting = true
        if (!player.active) {
            quitNow()
            return
        }
        quitTimer.start()
        player.item.finish()
    }
    onClosing: close => {
        close.accepted = mayClose
        if (!mayClose) quit()
    }
    Timer { id: quitTimer; interval: 2000; onTriggered: window.quitNow() }
    Connections {
        target: session
        function onIdle() { if (window.quitting) window.quitNow() }
    }
    function askQuit() {
        dialog.open(qsTr("Exit JFin TV Box?"), [qsTr("Stay"), qsTr("Exit")], -1, i => { if (i === 1) quit() })
    }

    // --- Playing ---
    function play(item) {
        if (item.resume > 0) {
            const at = Math.floor(item.resume), m = Math.floor(at / 60) % 60, h = Math.floor(at / 3600)
            const time = (h ? h + ":" + String(m).padStart(2, "0") : m) + ":" + String(at % 60).padStart(2, "0")
            dialog.open(item.name, [qsTr("Resume from %1").arg(time), qsTr("Start from the beginning")], -1,
                        i => startPlayer(item, i === 0 ? -1 : 0))
        } else {
            startPlayer(item, 0)
        }
    }
    function startPlayer(item, start) {
        player.active = true
        player.item.open(item, start)
    }
    function closePlayer() {
        player.active = false
        if (shell.active) shell.item.focusContent()
    }

    Loader {
        id: login
        anchors.fill: parent
        active: !client.authenticated
        focus: active
        sourceComponent: LoginPage {
            keyboard: keyboardOverlay
            focus: true
            Keys.onEscapePressed: if (!back()) window.askQuit()
        }
        onLoaded: item.focusStep()
    }

    Loader {
        id: shell
        anchors.fill: parent
        active: client.authenticated
        focus: active
        visible: !player.active
        onLoaded: item.focusContent()
        sourceComponent: FocusScope {
            id: main
            focus: true

            function focusContent() { stack.currentItem.forceActiveFocus() }
            function showPage(page) {
                nav.page = page
                stack.clear()
                const map = {
                    home: [homePage, {}], media: [folderPage, {}], "continue": [videosPage, { resumable: true }],
                    recent: [videosPage, {}], search: [searchPage, {}], settings: [settingsPage, {}]
                }
                stack.push(map[page][0], map[page][1])
                focusContent()
                if (page === "search") stack.currentItem.edit()
            }
            function openFolder(item) {
                const from = stack.currentItem, above = from.path
                const properties = { folder: item, path: above ? above + "  ›  " + item.name : item.name }
                // A folder inside a folder starts with the same sorting.
                if (from.sortBy) {
                    properties.sortBy = from.sortBy
                    properties.descending = from.descending
                }
                stack.push(folderPage, properties)
                focusContent()
            }

            Keys.onEscapePressed: {
                if (nav.activeFocus) {
                    if (nav.page === "home") window.askQuit()
                    else showPage("home")
                } else if (stack.depth > 1) {
                    stack.pop()
                    focusContent()
                } else {
                    nav.forceActiveFocus()
                }
            }

            NavBar {
                id: nav
                anchors { left: parent.left; right: parent.right; top: parent.top }
                onActivated: page => main.showPage(page)
                onLeaveDown: main.focusContent()
            }
            StackView {
                id: stack
                anchors { left: parent.left; right: parent.right; top: nav.bottom; bottom: parent.bottom }
                focus: true
                initialItem: homePage
                // Instant page changes keep the remote feeling quick.
                pushEnter: null; pushExit: null; popEnter: null; popExit: null; replaceEnter: null; replaceExit: null
            }
            Component { id: homePage; HomePage { onOpenFolder: item => main.openFolder(item); onPlay: item => window.play(item); onLeaveUp: nav.forceActiveFocus() } }
            Component { id: folderPage; FolderPage { dialog: window.dialog_; onOpenFolder: item => main.openFolder(item); onPlay: item => window.play(item); onLeaveUp: nav.forceActiveFocus() } }
            Component { id: videosPage; VideosPage { onPlay: item => window.play(item); onLeaveUp: nav.forceActiveFocus() } }
            Component { id: searchPage; SearchPage { keyboard: keyboardOverlay; onOpenFolder: item => main.openFolder(item); onPlay: item => window.play(item); onLeaveUp: nav.forceActiveFocus() } }
            Component { id: settingsPage; SettingsPage { dialog: window.dialog_; onLeaveUp: nav.forceActiveFocus(); onQuit: window.askQuit() } }
        }
    }
    readonly property var dialog_: dialog

    Loader {
        id: player
        anchors.fill: parent
        active: false
        sourceComponent: PlayerPage { dialog: window.dialog_; onClosed: window.closePlayer() }
    }

    Connections {
        target: client
        // The session may expire while something plays.
        function onSessionChanged() { if (!client.authenticated && player.active) player.active = false }
    }

    ChoiceDialog { id: dialog }
    Keyboard { id: keyboardOverlay }
}
