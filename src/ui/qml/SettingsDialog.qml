import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Settings dialog for user preferences (Theme, Language, ExifTool, Geocoding).
Dialog {
    id: root

    title: qsTr("Settings")
    modal: true
    dim: true

    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(540, parent.width - 32)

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

    header: Rectangle {
        height: 48
        color: "transparent"
        Label {
            anchors { left: parent.left; leftMargin: theme.spacingL; verticalCenter: parent.verticalCenter }
            text: root.title
            font.pixelSize: theme.subtitleSize
            font.bold: true
        }
    }

    contentItem: ScrollView {
        id: scroll
        implicitWidth: 480
        implicitHeight: Math.min(contentCol.implicitHeight + theme.spacingM,
                                 root.parent ? root.parent.height - 160 : 540)
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: contentCol
            width: scroll.availableWidth
            spacing: theme.spacingM

            // --- Section: General / Appearance ---
            Label {
                text: qsTr("Appearance & Personalization")
                font.pixelSize: theme.bodySize
                font.bold: true
                opacity: theme.textSecondaryOpacity
            }

            GridLayout {
                columns: 2
                columnSpacing: theme.spacingM
                rowSpacing: theme.spacingS
                Layout.fillWidth: true

                Label {
                    text: qsTr("Language")
                    font.pixelSize: theme.bodySize
                }
                ComboBox {
                    id: langCombo
                    Layout.fillWidth: true
                    font.pixelSize: theme.bodySize
                    model: [qsTr("System Default"), "Português (Brasil)", "English"]
                    currentIndex: {
                        const l = app.language
                        if (l === "pt_BR" || l === "pt") return 1
                        if (l === "en") return 2
                        return 0
                    }
                    onActivated: {
                        if (currentIndex === 1) app.language = "pt_BR"
                        else if (currentIndex === 2) app.language = "en"
                        else app.language = "system"
                    }
                }

                Label {
                    text: qsTr("Theme")
                    font.pixelSize: theme.bodySize
                }
                ComboBox {
                    id: themeCombo
                    Layout.fillWidth: true
                    font.pixelSize: theme.bodySize
                    model: [qsTr("System Default"), qsTr("Dark"), qsTr("Light")]
                    currentIndex: {
                        const t = app.theme
                        if (t === "dark") return 1
                        if (t === "light") return 2
                        return 0
                    }
                    onActivated: {
                        if (currentIndex === 1) app.theme = "dark"
                        else if (currentIndex === 2) app.theme = "light"
                        else app.theme = "system"
                    }
                }

                Label {
                    text: qsTr("Backdrop effect")
                    font.pixelSize: theme.bodySize
                }
                ComboBox {
                    id: backdropCombo
                    Layout.fillWidth: true
                    font.pixelSize: theme.bodySize
                    model: [qsTr("Acrylic (Frosted Glass Blur)"), qsTr("Mica (Wallpaper Tint)"), qsTr("Mica Alt (Tabbed)"), qsTr("None (Solid)")]
                    currentIndex: {
                        const b = app.backdrop
                        if (b === "mica") return 1
                        if (b === "mica-alt") return 2
                        if (b === "none") return 3
                        return 0 // "acrylic" default
                    }
                    onActivated: {
                        if (currentIndex === 1) app.backdrop = "mica"
                        else if (currentIndex === 2) app.backdrop = "mica-alt"
                        else if (currentIndex === 3) app.backdrop = "none"
                        else app.backdrop = "acrylic"
                    }
                }
            }

        Label {
            text: qsTr("Language changes will take full effect upon restarting the application.")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
            wrapMode: Text.WordWrap
            Layout.fillWidth: true
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
        }

        // --- Section: Behavior ---
        Label {
            text: qsTr("Behavior & Metadata")
            font.pixelSize: theme.bodySize
            font.bold: true
            opacity: theme.textSecondaryOpacity
        }

        CheckBox {
            text: qsTr("Treat QuickTime and MP4 timestamps as UTC (-api QuickTimeUTC=1)")
            checked: app.quickTimeUtc
            font.pixelSize: theme.bodySize
            onToggled: app.quickTimeUtc = checked
        }

        CheckBox {
            text: qsTr("Show offline city and place names in the grid")
            checked: app.showPlaceNames
            font.pixelSize: theme.bodySize
            onToggled: app.showPlaceNames = checked
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
        }

        // --- Section: ExifTool Engine ---
        Label {
            text: qsTr("ExifTool Engine")
            font.pixelSize: theme.bodySize
            font.bold: true
            opacity: theme.textSecondaryOpacity
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: theme.spacingS

            TextField {
                id: exifPathField
                Layout.fillWidth: true
                font.pixelSize: theme.captionSize
                placeholderText: qsTr("Bundled ExifTool (Default)")
                text: app.exifToolPath
                onEditingFinished: app.exifToolPath = text
            }
            Button {
                text: qsTr("Browse…")
                font.pixelSize: theme.captionSize
                onClicked: exifToolFileDialog.open()
            }
        }

        Label {
            text: qsTr("Status: %1").arg(app.exifToolStatus)
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }

        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: Qt.rgba(palette.text.r, palette.text.g, palette.text.b, 0.1)
        }

        // --- Section: About ---
        Label {
            text: qsTr("About EXIF GUI Editor")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
            Layout.alignment: Qt.AlignHCenter
        }
        Label {
            text: qsTr("Version 1.0 • Built with Qt 6 & FluentWinUI3")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
            Layout.alignment: Qt.AlignHCenter
        }
    }
}

    FileDialog {
        id: exifToolFileDialog
        title: qsTr("Choose ExifTool Executable")
        nameFilters: ["Executables (exiftool.exe)", "All files (*)"]
        onAccepted: {
            const path = selectedFile.toString().replace(/^file:\/\/\//, "")
            app.exifToolPath = path
            exifPathField.text = path
        }
    }
}
