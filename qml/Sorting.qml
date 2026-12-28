pragma Singleton
import QtQuick

// The ways to sort a folder: Jellyfin's names for them, and ours.
QtObject {
    readonly property var keys: ["SortName", "DateCreated", "DatePlayed", "PlayCount"]
    readonly property var names: [qsTr("Title"), qsTr("Date Added"), qsTr("Date Viewed"), qsTr("Plays")]
    function name(key) { return names[Math.max(0, keys.indexOf(key))] }
    function order(descending) { return descending ? qsTr("Descending") : qsTr("Ascending") }
}
