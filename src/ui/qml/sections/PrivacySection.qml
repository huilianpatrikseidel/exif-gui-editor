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
    spacing: theme.spacingS

    CheckBox {
        text: qsTr("Remove all metadata")
        checked: app.stripAll
        onToggled: app.stripAll = checked
    }

    ColumnLayout {
        visible: app.stripAll
        Layout.leftMargin: theme.spacingXl
        Layout.fillWidth: true
        spacing: theme.spacingXs

        CheckBox {
            text: qsTr("Keep the capture date")
            checked: app.keepDatesWhenStripping
            onToggled: app.keepDatesWhenStripping = checked
        }
        Label {
            Layout.fillWidth: true
            Layout.leftMargin: theme.spacingXl
            wrapMode: Text.WordWrap
            font.pixelSize: theme.captionSize
            opacity: theme.textTertiaryOpacity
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
        Layout.leftMargin: theme.spacingXl
        visible: app.stripCameraIdentity
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        opacity: theme.textTertiaryOpacity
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
        Layout.leftMargin: theme.spacingXl
        visible: app.stripGps
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        opacity: theme.textTertiaryOpacity
        text: qsTr("Every place a position hides, including the XMP copy and all " +
                   "three QuickTime atoms in a video.")
    }

    // Only ever shown for a real consequence, so it stays worth reading.
    Label {
        Layout.fillWidth: true
        Layout.topMargin: theme.spacingXs
        visible: app.privacyWarning.length > 0
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        text: app.privacyWarning
        color: palette.text
        opacity: theme.textSecondaryOpacity
    }
}
