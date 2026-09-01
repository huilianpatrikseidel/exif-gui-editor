import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Where the results go.
//
// In place is the default because it is what the batch is usually for, and
// because writing to a folder needs room for a whole second copy of everything
// rather than one file at a time.
ColumnLayout {
    id: root
    spacing: 6

    ButtonGroup { id: destinations }

    RadioButton {
        text: qsTr("Rewrite the originals")
        checked: app.destinationFolder.length === 0
        ButtonGroup.group: destinations
        onCheckedChanged: if (checked) app.destinationFolder = ""
    }

    RadioButton {
        id: toFolder
        text: qsTr("Write copies to a folder")
        ButtonGroup.group: destinations
    }

    RowLayout {
        visible: toFolder.checked
        Layout.leftMargin: 20
        Layout.fillWidth: true

        // Editable rather than a label: a path is often already on the
        // clipboard, and typing one is faster than walking a folder tree.
        TextField {
            id: pathField
            Layout.fillWidth: true
            placeholderText: qsTr("no folder chosen")
            text: app.destinationFolder
            onEditingFinished: app.destinationFolder = text
        }
        Button {
            text: qsTr("Choose…")
            onClicked: destinationDialog.open()
        }
    }

    CheckBox {
        visible: toFolder.checked
        Layout.leftMargin: 20
        enabled: app.destinationFolder.length > 0
        text: qsTr("Delete each original after it is copied")
        checked: app.removeOriginal
        onCheckedChanged: app.removeOriginal = checked
    }

    FolderDialog {
        id: destinationDialog
        title: qsTr("Choose a destination folder")
        onAccepted: {
            app.destinationFolder = selectedFolder
            pathField.text = app.destinationFolder
        }
    }
}
