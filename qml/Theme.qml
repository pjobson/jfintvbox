pragma Singleton
import QtQuick

QtObject {
    // One design pixel on a 1080p screen; everything scales with the window.
    property real u: 1

    readonly property color background: "#101418"
    readonly property color surface: "#1c232a"
    readonly property color surfaceHigh: "#2a343d"
    readonly property color text: "#f2f4f5"
    readonly property color muted: "#a3b0ba"
    readonly property color accent: "#ffb545"
    readonly property color accentText: "#1c1303"
    readonly property color danger: "#ff8a75"

    readonly property real title: 44 * u
    readonly property real heading: 34 * u
    readonly property real body: 28 * u
    readonly property real small: 23 * u
    // Keeps content clear of the edges TVs tend to cut off.
    readonly property real margin: 72 * u
}
