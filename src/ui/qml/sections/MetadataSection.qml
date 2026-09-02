import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Copyright, credit, caption and keywords.
//
// Every box empty means "leave these alone". A blank box never clears a field -
// one control cannot mean both, and quietly wiping a copyright because a box
// was left empty is not a mistake worth risking. Clearing is Privacy's job, and
// the note at the bottom says so.
ColumnLayout {
    id: root
    spacing: theme.spacingS

    component Field: ColumnLayout {
        id: field
        property alias label: caption.text
        property alias placeholder: input.placeholderText
        property alias text: input.text
        property alias hint: note.text
        signal edited(string value)

        Layout.fillWidth: true
        spacing: theme.spacingXs / 2

        Label {
            id: caption
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }
        TextField {
            id: input
            Layout.fillWidth: true
            font.pixelSize: theme.bodySize
            // Accessible.name from the label: Qt Quick gives a bare TextField no
            // name of its own, which leaves it anonymous to a screen reader and
            // indistinguishable to anything driving the UI.
            Accessible.name: caption.text
            onEditingFinished: field.edited(text)
        }
        Label {
            id: note
            Layout.fillWidth: true
            visible: text.length > 0
            wrapMode: Text.WordWrap
            font.pixelSize: theme.captionSize
            opacity: theme.textTertiaryOpacity
        }
    }

    Field {
        label: qsTr("Copyright")
        placeholder: qsTr("© 2026 Your Name")
        text: app.copyright
        onEdited: (value) => app.copyright = value
    }

    Field {
        label: qsTr("Creator")
        placeholder: qsTr("who took it")
        text: app.creator
        onEdited: (value) => app.creator = value
    }

    Field {
        label: qsTr("Credit")
        placeholder: qsTr("who should be credited")
        text: app.credit
        onEdited: (value) => app.credit = value
    }

    Field {
        label: qsTr("Caption")
        placeholder: qsTr("what this is")
        text: app.caption
        onEdited: (value) => app.caption = value
    }

    Field {
        label: qsTr("Keywords")
        placeholder: qsTr("beach, family, 2026")
        text: app.keywords
        hint: qsTr("Separated by commas. Replaces the keywords a file already has " +
                   "rather than adding to them.")
        onEdited: (value) => app.keywords = value
    }

    Label {
        Layout.fillWidth: true
        Layout.topMargin: theme.spacingXs
        wrapMode: Text.WordWrap
        font.pixelSize: theme.captionSize
        opacity: theme.textTertiaryOpacity
        text: qsTr("An empty box leaves that field as it is. To remove what a file " +
                   "already carries, use Privacy.")
    }
}
