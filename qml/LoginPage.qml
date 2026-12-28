import QtQuick

FocusScope {
    id: root
    // "server", then "quick" (Quick Connect) or "password"
    property string step: "server"
    property bool autoConnect: client.serverUrl === ""
    property string userName: client.userName
    property string password
    property var keyboard

    function askAddress() {
        keyboard.open(qsTr("Server address"), client.serverUrl, false, text => client.connectToServer(text))
    }
    function focusStep() {
        if (step === "server") serverList.forceActiveFocus()
        else if (step === "quick") usePassword.forceActiveFocus()
        else userField.forceActiveFocus()
    }
    // Returns false when there is nothing to go back to.
    function back() {
        if (step === "server") return false
        client.clearError()
        if (step === "password" && client.quickConnectAvailable) {
            showQuickConnect()
        } else {
            client.cancelQuickConnect()
            step = "server"
            focusStep()
        }
        return true
    }
    function showQuickConnect() {
        step = "quick"
        focusStep()
        client.startQuickConnect()
    }
    function showPassword() {
        client.cancelQuickConnect()
        client.clearError()
        step = "password"
        focusStep()
    }

    readonly property var servers: {
        const list = client.discovered.map(s => ({ name: s.name, address: s.address }))
        if (client.serverUrl && !list.some(s => s.address === client.serverUrl))
            list.unshift({ name: client.serverName || client.serverUrl, address: client.serverUrl })
        if (!client.scanning) list.push({ name: qsTr("Search again"), address: "scan" })
        list.push({ name: qsTr("Enter an address…"), address: "" })
        return list
    }

    Component.onCompleted: { client.discoverServers(); focusStep() }

    Connections {
        target: client
        function onServerReady() {
            root.autoConnect = false
            root.password = ""
            if (client.quickConnectAvailable) root.showQuickConnect()
            else root.showPassword()
        }
        // The usual home has one server: go straight to signing in.
        function onScanFinished() {
            if (root.autoConnect && root.step === "server" && !client.busy && !root.keyboard.visible && client.discovered.length === 1)
                client.connectToServer(client.discovered[0].address)
            root.autoConnect = false
        }
    }

    Column {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 110 * Theme.u }
        spacing: 14 * Theme.u
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.step === "server" ? qsTr("Choose your Jellyfin server") : qsTr("Sign in to %1").arg(client.serverName || client.serverUrl)
            textFormat: Text.PlainText
            font { pixelSize: Theme.title * 1.2; weight: Font.DemiBold }
            color: Theme.text
        }
        StatusText {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 1300 * Theme.u
            height: 80 * Theme.u
            text: client.error || (client.busy ? qsTr("Connecting…")
                : root.step !== "server" ? "" : client.scanning ? qsTr("Looking for servers on your network…")
                : client.discovered.length ? "" : qsTr("No servers found on your network."))
            color: client.error ? Theme.danger : Theme.muted
        }
    }

    ListView {
        id: serverList
        visible: root.step === "server"
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 340 * Theme.u; bottom: parent.bottom; bottomMargin: Theme.margin }
        width: 1000 * Theme.u
        spacing: 16 * Theme.u
        model: root.servers
        delegate: TvButton {
            required property var modelData
            required property int index
            width: ListView.view.width
            focus: ListView.isCurrentItem
            text: modelData.name
            value: modelData.address === "scan" ? "" : modelData.address
            centered: false
            enabled: !client.busy || activeFocus
            onActiveFocusChanged: if (activeFocus) serverList.currentIndex = index
            onClicked: {
                if (client.busy) return
                if (modelData.address === "scan") client.discoverServers()
                else if (modelData.address) client.connectToServer(modelData.address)
                else root.askAddress()
            }
        }
    }

    Column {
        visible: root.step === "quick"
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 340 * Theme.u }
        width: 1000 * Theme.u
        spacing: 40 * Theme.u
        StatusText {
            width: parent.width
            text: qsTr("On a device where you are already signed in, open your Jellyfin user menu, choose Quick Connect and enter this code:")
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: client.quickConnectCode.replace(/(...)(?=.)/g, "$1 ") || "…"
            font { pixelSize: 170 * Theme.u; weight: Font.Bold; letterSpacing: 8 * Theme.u }
            color: Theme.accent
        }
        TvButton {
            id: usePassword
            anchors.horizontalCenter: parent.horizontalCenter
            width: 760 * Theme.u
            text: qsTr("Use username and password")
            onClicked: root.showPassword()
        }
    }

    Column {
        visible: root.step === "password"
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 340 * Theme.u }
        width: 860 * Theme.u
        spacing: 16 * Theme.u
        TvButton {
            id: userField
            width: parent.width
            centered: false
            text: qsTr("Username")
            value: root.userName
            KeyNavigation.down: passwordField
            onClicked: root.keyboard.open(qsTr("Username"), root.userName, false, t => {
                root.userName = t
                passwordField.forceActiveFocus()
            })
        }
        TvButton {
            id: passwordField
            width: parent.width
            centered: false
            text: qsTr("Password")
            value: "•".repeat(root.password.length)
            KeyNavigation.down: signIn
            onClicked: root.keyboard.open(qsTr("Password"), root.password, true, t => {
                root.password = t
                signIn.forceActiveFocus()
            })
        }
        TvButton {
            id: signIn
            width: parent.width
            text: client.busy ? qsTr("Signing in…") : qsTr("Sign in")
            KeyNavigation.down: useQuick
            onClicked: if (!client.busy && root.userName) client.login(root.userName, root.password)
        }
        TvButton {
            id: useQuick
            visible: client.quickConnectAvailable
            width: parent.width
            text: qsTr("Use Quick Connect")
            onClicked: root.showQuickConnect()
        }
    }
}
