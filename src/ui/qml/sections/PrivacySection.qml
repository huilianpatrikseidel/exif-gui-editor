import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// What to remove before the file leaves your hands.
//
// Deletions are written before every other change in the same command, because
// ExifTool applies assignments in order - so a strip and a new copyright in one
// batch keep the copyright. That ordering lives in TagRecipe; this section only
// says what to remove.
ColumnLayout {
    id: root
    spacing: 6

    readonly property int captionSize: 12

    CheckBox {
        text: qsTr("Remove all metadata")
        checked: app.stripAll
        onToggled: app.stripAll = checked
    }

    ColumnLayout {
        visible: app.stripAll
        Layout.leftMargin: 20
        Layout.fillWidth: true
        spacing: 4

        CheckBox {
            text: qsTr("Keep the capture date")
            checked: app.keepDatesWhenStripping
            onToggled: app.keepDatesWhenStripping = checked
        }
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            wrapMode: Text.WordWrap
            font.pixelSize: root.captionSize
            opacity: 0.55
            text: qsTr("Writes the date back after the strip, so the file still " +
                       "knows when it was taken.")
        }
    }

    CheckBox {
        text: qsTr("Remove camera identification")
        checked: app.stripCameraIdentity
        onToggled: app.stripCameraIdentity = checked
    }
    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 20
        visible: app.stripCameraIdentity
        wrapMode: Text.WordWrap
        font.pixelSize: root.captionSize
        opacity: 0.55
        text: qsTr("Make, model, lens, software and the serial numbers that tie a " +
                   "set of photos to one physical camera.")
    }

    CheckBox {
        text: qsTr("Remove location")
        checked: app.stripGps
        onToggled: app.stripGps = checked
    }
    Label {
        Layout.fillWidth: true
        Layout.leftMargin: 20
        visible: app.stripGps
        wrapMode: Text.WordWrap
        font.pixelSize: root.captionSize
        opacity: 0.55
        text: qsTr("Every place a position hides, including the XMP copy and all " +
                   "three QuickTime atoms in a video.")
    }

    // Only ever shown for a real consequence, so it stays worth reading.
    Label {
        Layout.fillWidth: true
        Layout.topMargin: 4
        visible: app.privacyWarning.length > 0
        wrapMode: Text.WordWrap
        font.pixelSize: root.captionSize
        text: app.privacyWarning
        color: palette.text
        opacity: 0.85
    }
}
