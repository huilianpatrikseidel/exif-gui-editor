import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Dialog to manage user-defined filename rename presets.
Dialog {
    id: root

    title: qsTr("Manage Rename Presets")
    header: null
    modal: true
    dim: true

    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(620, parent.width - 32)

    standardButtons: Dialog.Close

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.dark ? 0.60 : 0.35)
    }

    background: Rectangle {
        color: theme.dark ? "#262626" : "#FFFFFF"
        radius: theme.surfaceRadius
        border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, theme.dark ? 0.18 : 0.12)
        border.width: 1
    }

    topPadding: theme.spacingL
    bottomPadding: theme.spacingM
    leftPadding: theme.spacingL
    rightPadding: theme.spacingL

    property int editingIndex: -1
    property bool isAddingNew: false

    function startAdd(initialMask) {
        editingIndex = -1
        isAddingNew = true
        presetNameField.text = ""
        presetMaskField.text = initialMask && initialMask.length > 0 ? initialMask : app.defaultRenameMask
        presetNameField.forceActiveFocus()
        open()
    }

    function startEdit(index, name, mask) {
        editingIndex = index
        isAddingNew = false
        presetNameField.text = name
        presetMaskField.text = mask
        presetNameField.forceActiveFocus()
    }

    function cancelEdit() {
        editingIndex = -1
        isAddingNew = false
        presetNameField.text = ""
        presetMaskField.text = ""
    }

    contentItem: ScrollView {
        id: scroll
        implicitWidth: 540
        implicitHeight: Math.min(contentCol.implicitHeight + theme.spacingM,
                                 root.parent ? root.parent.height - 120 : 640)
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: contentCol
            width: scroll.availableWidth
            spacing: theme.spacingM

            // --- Title & Subtitle ---
            Label {
                text: root.title
                font.pixelSize: theme.titleSize
                font.weight: Font.DemiBold
            }

            Label {
                text: qsTr("Create, edit or remove your custom file renaming presets.")
                font.pixelSize: theme.bodySize
                opacity: theme.textSecondaryOpacity
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
            }

            // --- Section: User Presets List ---
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Your Presets (%1)").arg(app.userRenamePresets.length)
                    font.pixelSize: theme.bodySize
                    font.bold: true
                    Layout.fillWidth: true
                }

                Button {
                    text: qsTr("+ New Preset")
                    highlighted: true
                    font.pixelSize: theme.captionSize
                    visible: !root.isAddingNew && root.editingIndex < 0
                    onClicked: root.startAdd("")
                }
            }

            // Empty state if no user presets
            Label {
                visible: app.userRenamePresets.length === 0 && !root.isAddingNew
                text: qsTr("No user presets created yet. Click '+ New Preset' to save your first custom pattern.")
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
                Layout.topMargin: theme.spacingXs
                Layout.bottomMargin: theme.spacingXs
            }

            // Presets List
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: app.userRenamePresets.length > 0 && !root.isAddingNew && root.editingIndex < 0

                Repeater {
                    model: app.userRenamePresets

                    delegate: Rectangle {
                        required property var modelData
                        required property int index

                        Layout.fillWidth: true
                        implicitHeight: 52
                        radius: theme.controlRadius
                        color: theme.dark ? Qt.rgba(1, 1, 1, 0.04) : Qt.rgba(0, 0, 0, 0.03)
                        border.color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.08)
                        border.width: 1

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: modelData.name || qsTr("Untitled Preset")
                                    font.pixelSize: theme.bodySize
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }

                                Label {
                                    text: modelData.mask || ""
                                    font.pixelSize: theme.captionSize
                                    font.family: "Consolas, monospace"
                                    opacity: theme.textSecondaryOpacity
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            Button {
                                text: qsTr("Edit")
                                flat: true
                                font.pixelSize: theme.captionSize
                                onClicked: root.startEdit(index, modelData.name, modelData.mask)
                            }

                            Button {
                                text: qsTr("Delete")
                                flat: true
                                font.pixelSize: theme.captionSize
                                onClicked: app.deleteUserRenamePreset(index)
                            }
                        }
                    }
                }
            }

            // --- Form for Adding / Editing Preset ---
            Rectangle {
                Layout.fillWidth: true
                visible: root.isAddingNew || root.editingIndex >= 0
                radius: theme.surfaceRadius
                color: theme.dark ? Qt.rgba(1, 1, 1, 0.05) : Qt.rgba(0, 0, 0, 0.03)
                border.color: palette.highlight
                border.width: 1
                implicitHeight: editCol.implicitHeight + 24

                ColumnLayout {
                    id: editCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8

                    Label {
                        text: root.isAddingNew ? qsTr("Create New Preset") : qsTr("Edit Preset")
                        font.pixelSize: theme.bodySize
                        font.bold: true
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Name:")
                            font.pixelSize: theme.bodySize
                            Layout.preferredWidth: 60
                        }

                        TextField {
                            id: presetNameField
                            Layout.fillWidth: true
                            font.pixelSize: theme.bodySize
                            placeholderText: qsTr("e.g. Vacation Photos")
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Label {
                            text: qsTr("Mask:")
                            font.pixelSize: theme.bodySize
                            Layout.preferredWidth: 60
                        }

                        TextField {
                            id: presetMaskField
                            Layout.fillWidth: true
                            font.pixelSize: theme.bodySize
                            font.family: "Consolas, monospace"
                            placeholderText: "%Y-%m-%d %H-%M-%S - %%f.%%e"
                        }
                    }

                    RowLayout {
                        Layout.alignment: Qt.AlignRight
                        spacing: 8
                        Layout.topMargin: 4

                        Button {
                            text: qsTr("Cancel")
                            flat: true
                            onClicked: root.cancelEdit()
                        }

                        Button {
                            text: qsTr("Save Preset")
                            highlighted: true
                            enabled: presetNameField.text.trimmed().length > 0 && presetMaskField.text.trimmed().length > 0
                            onClicked: {
                                if (root.isAddingNew) {
                                    app.addUserRenamePreset(presetNameField.text.trimmed(), presetMaskField.text.trimmed())
                                } else if (root.editingIndex >= 0) {
                                    app.updateUserRenamePreset(root.editingIndex, presetNameField.text.trimmed(), presetMaskField.text.trimmed())
                                }
                                root.cancelEdit()
                            }
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
            }

            // --- Instructions & Tags Documentation ---
            Label {
                text: qsTr("Formatting Tags Reference")
                font.pixelSize: theme.bodySize
                font.bold: true
                opacity: theme.textSecondaryOpacity
            }

            GridLayout {
                columns: 2
                columnSpacing: theme.spacingL
                rowSpacing: 4
                Layout.fillWidth: true

                Repeater {
                    model: [
                        { tag: "%Y", desc: qsTr("Year with 4 digits (e.g. 2026)") },
                        { tag: "%y", desc: qsTr("Year with 2 digits (e.g. 26)") },
                        { tag: "%m", desc: qsTr("Month number 01–12") },
                        { tag: "%d", desc: qsTr("Day of month 01–31") },
                        { tag: "%H", desc: qsTr("Hour in 24h format 00–23") },
                        { tag: "%M", desc: qsTr("Minute 00–59") },
                        { tag: "%S", desc: qsTr("Second 00–59") },
                        { tag: "%%f", desc: qsTr("Original filename (without extension)") },
                        { tag: "%%e", desc: qsTr("Original file extension (e.g. jpg, mp4)") },
                        { tag: "%%-c", desc: qsTr("Sequential copy number if duplicate (-1, -2)") }
                    ]

                    delegate: RowLayout {
                        required property var modelData
                        spacing: 8
                        Layout.fillWidth: true

                        Rectangle {
                            implicitWidth: 42
                            implicitHeight: 22
                            radius: 3
                            color: theme.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06)
                            Label {
                                anchors.centerIn: parent
                                text: modelData.tag
                                font.pixelSize: 11
                                font.family: "Consolas, monospace"
                                font.bold: true
                            }
                        }

                        Label {
                            text: modelData.desc
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
}
