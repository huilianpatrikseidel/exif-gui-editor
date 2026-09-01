import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One collapsible block in the options column.
//
// Replaces the tab strip the original tool used. Tabs hide state: with five of
// them there is no way to see that a filter is set on one while typing a date on
// another. Sections stack, so everything active stays visible at once.
ColumnLayout {
    id: section

    property alias title: header.text
    property string subtitle: ""
    property bool expanded: false
    // Sections gain content one phase at a time; a header that expands to
    // nothing is worse than one that plainly is not ready.
    property bool ready: true
    default property alias content: contentHolder.data

    spacing: 2
    Layout.fillWidth: true

    ItemDelegate {
        id: header
        Layout.fillWidth: true
        enabled: section.ready
        padding: 4
        onClicked: section.expanded = !section.expanded

        contentItem: RowLayout {
            spacing: 6
            Label {
                text: "›"                      // chevron
                rotation: section.expanded ? 90 : 0
                Behavior on rotation { NumberAnimation { duration: 120 } }
                font.pixelSize: 14
                opacity: 0.8
            }
            Label {
                text: header.text
                Layout.fillWidth: true
                font.weight: Font.DemiBold
            }
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 8
        text: section.subtitle
        visible: text.length > 0
        wrapMode: Text.WordWrap
        opacity: 0.65
        font.pixelSize: 12
    }

    ColumnLayout {
        id: contentHolder
        Layout.fillWidth: true
        Layout.leftMargin: 8
        Layout.topMargin: 4
        visible: section.expanded && section.ready
    }

    Item { Layout.preferredHeight: 6 }
}
