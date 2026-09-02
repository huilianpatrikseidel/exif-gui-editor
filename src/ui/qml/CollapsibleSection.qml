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

    spacing: theme.spacingXs / 2
    Layout.fillWidth: true

    ItemDelegate {
        id: header
        Layout.fillWidth: true
        enabled: section.ready
        padding: theme.spacingXs
        onClicked: section.expanded = !section.expanded

        contentItem: RowLayout {
            spacing: theme.spacingS
            Label {
                text: "›"                      // chevron
                rotation: section.expanded ? 90 : 0
                Behavior on rotation { NumberAnimation { duration: 120 } }
                font.pixelSize: theme.bodySize
                opacity: theme.textSecondaryOpacity
            }
            Label {
                text: header.text
                Layout.fillWidth: true
                // Body Strong: the same size as Body, distinguished by weight.
                font.pixelSize: theme.bodySize
                font.weight: Font.DemiBold
            }
        }
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingS
        text: section.subtitle
        visible: text.length > 0
        wrapMode: Text.WordWrap
        opacity: theme.textSecondaryOpacity
        font.pixelSize: theme.captionSize
    }

    ColumnLayout {
        id: contentHolder
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingS
        Layout.topMargin: theme.spacingXs
        visible: section.expanded && section.ready
    }

    Item { Layout.preferredHeight: theme.spacingS }
}
