import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Filename mask presets and custom editor.
//
// Dropdown includes built-in factory presets, user-defined presets, and a custom
// pattern editor with live grid preview and saving capability.
ColumnLayout {
    id: root
    spacing: theme.spacingS

    property var presetsList: buildPresetsModel()
    readonly property bool isCustomSelected: {
        if (!presetCombo || presetCombo.currentIndex < 0 || presetCombo.currentIndex >= presetsList.length)
            return false
        return presetsList[presetCombo.currentIndex].isCustom === true
    }

    function buildPresetsModel() {
        const list = []
        // Factory presets
        const factories = app.factoryRenamePresets
        for (let i = 0; i < factories.length; ++i) {
            list.push({
                name: factories[i].name,
                mask: factories[i].mask,
                isCustom: false,
                isUser: false
            })
        }
        // User presets
        const users = app.userRenamePresets
        for (let j = 0; j < users.length; ++j) {
            list.push({
                name: "★ " + users[j].name,
                mask: users[j].mask,
                isCustom: false,
                isUser: true,
                userIndex: j
            })
        }
        // Custom option
        list.push({
            name: qsTr("Custom pattern…"),
            mask: "",
            isCustom: true,
            isUser: false
        })
        return list
    }

    function refreshModelAndSelect(targetMask) {
        presetsList = buildPresetsModel()
        if (targetMask && targetMask.length > 0) {
            for (let i = 0; i < presetsList.length; ++i) {
                if (presetsList[i].mask === targetMask) {
                    presetCombo.currentIndex = i
                    return
                }
            }
        }
    }

    Connections {
        target: app
        function onUserRenamePresetsChanged() {
            const cur = root.presetsList && presetCombo.currentIndex >= 0 && presetCombo.currentIndex < root.presetsList.length
                        ? root.presetsList[presetCombo.currentIndex] : null
            root.presetsList = root.buildPresetsModel()
            if (cur) {
                for (let i = 0; i < root.presetsList.length; ++i) {
                    if (root.presetsList[i].name === cur.name) {
                        presetCombo.currentIndex = i
                        return
                    }
                }
            }
        }
    }

    CheckBox {
        id: enabled
        text: qsTr("Rename files")
        onCheckedChanged: {
            if (!checked) {
                app.renameMask = ""
            } else {
                if (root.isCustomSelected) {
                    app.renameMask = maskField.text
                } else {
                    app.renameMask = root.presetsList[presetCombo.currentIndex].mask
                }
            }
        }
    }

    // Presets Row: ComboBox + Manage Button
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: enabled.checked
        spacing: 6

        ComboBox {
            id: presetCombo
            Layout.fillWidth: true
            font.pixelSize: theme.captionSize
            model: root.presetsList.map(p => p.name)
            currentIndex: 0

            onActivated: {
                const item = root.presetsList[currentIndex]
                if (item.isCustom) {
                    app.renameMask = maskField.text
                } else {
                    app.renameMask = item.mask
                }
            }
        }

        Button {
            text: qsTr("Manage…")
            font.pixelSize: theme.captionSize
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Manage custom user presets")
            onClicked: presetDialog.open()
        }
    }

    // Custom Mask Input (shown only when 'Custom pattern…' is selected)
    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        visible: enabled.checked && root.isCustomSelected
        spacing: 6

        TextField {
            id: maskField
            Layout.fillWidth: true
            font.pixelSize: theme.captionSize
            font.family: "Consolas, monospace"
            text: app.defaultRenameMask
            placeholderText: "%Y-%m-%d %H-%M-%S - %%f.%%e"
            // Live update of the preview in the grid
            onTextChanged: if (enabled.checked && root.isCustomSelected) app.renameMask = text
        }

        Button {
            text: qsTr("Save…")
            font.pixelSize: theme.captionSize
            highlighted: true
            enabled: maskField.text.trimmed().length > 0 && app.renameMaskError.length === 0
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Save this custom pattern as a new user preset")
            onClicked: presetDialog.startAdd(maskField.text.trimmed())
        }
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

    RenamePresetDialog {
        id: presetDialog
    }
}
