import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Filename mask, in the notation the original tool uses.
//
// The grid previews the resulting name per file, so the mask never has to be
// understood in the abstract - the answer is on screen while it is typed.
ColumnLayout {
    id: root
    spacing: theme.spacingS

    CheckBox {
        id: enabled
        text: qsTr("Rename files")
        onCheckedChanged: app.renameMask = checked ? maskField.text : ""
    }

    TextField {
        id: maskField
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: enabled.checked
        text: app.defaultRenameMask
        // Live rather than on editing-finished: the point of the preview is to
        // answer the question while the mask is being typed.
        onTextChanged: if (enabled.checked) app.renameMask = text
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: enabled.checked && app.renameMaskError.length > 0
        text: app.renameMaskError
        wrapMode: Text.WordWrap
        color: theme.critical
        font.pixelSize: theme.captionSize
    }

    Label {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: enabled.checked
        text: app.renameTokens.join("   ")
        wrapMode: Text.WordWrap
        opacity: theme.textSecondaryOpacity
        font.pixelSize: theme.captionSize
    }
}
