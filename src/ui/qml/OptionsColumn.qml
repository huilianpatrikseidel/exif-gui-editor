import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "sections"

// The right-hand column: what to change, and the Export button that commits it.
Item {
    id: root

    ScrollView {
        id: scroll
        anchors { left: parent.left; right: parent.right; top: parent.top
                  bottom: footer.top }
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            width: scroll.availableWidth
            spacing: 4

            // The five tabs of the original tool, plus the two capabilities it
            // lacks. Order follows how a batch is actually assembled: decide the
            // dates, then the place, then the name, then everything cosmetic.
            // First because it is a precondition for everything below: whether
            // the originals are replaced changes what Export means.
            CollapsibleSection {
                title: qsTr("Output")
                subtitle: qsTr("Rewrite the originals, or write copies elsewhere.")
                OutputSection { Layout.fillWidth: true }
            }

            CollapsibleSection {
                title: qsTr("Date and time")
                subtitle: qsTr("Shift by an offset, set an absolute date, or read it " +
                               "from the filename.")
                expanded: true
                DateSection { Layout.fillWidth: true }
            }

            CollapsibleSection {
                title: qsTr("Location")
                subtitle: qsTr("From a GPS track log, or interpolated between files that " +
                               "already have one.")
                LocationSection { Layout.fillWidth: true }
            }
            CollapsibleSection {
                title: qsTr("Rename")
                subtitle: qsTr("Build filenames from the capture date.")
                RenameSection { Layout.fillWidth: true }
            }
            CollapsibleSection {
                title: qsTr("Metadata")
                subtitle: qsTr("Copyright, credit, keywords and caption.")
                MetadataSection { Layout.fillWidth: true }
            }
            CollapsibleSection {
                title: qsTr("Privacy")
                subtitle: qsTr("Strip EXIF, camera identification or GPS.")
                PrivacySection { Layout.fillWidth: true }
            }
            CollapsibleSection {
                title: qsTr("Filters")
                subtitle: qsTr("Narrow the batch by camera or by date.")
                FiltersSection { Layout.fillWidth: true }
            }
            CollapsibleSection {
                title: qsTr("Watermark")
                subtitle: qsTr("Stamp a caption onto JPEGs.")
                ready: false
            }

            Item { Layout.preferredHeight: 12 }
        }
    }

    ColumnLayout {
        id: footer
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom
                  margins: 12 }
        spacing: 8

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: palette.mid
            opacity: 0.4
        }

        Label {
            Layout.fillWidth: true
            text: app.summaryText
            wrapMode: Text.WordWrap
            font.pixelSize: 12
            opacity: 0.85
        }

        Button {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            // highlighted is what the FluentWinUI3 style paints as the accent
            // button, following the accent colour configured in Windows rather
            // than one invented here.
            highlighted: true
            enabled: app.canExport
            text: app.exporting ? qsTr("Exporting…") : qsTr("Export")
            onClicked: window.requestExport()
        }
    }
}
