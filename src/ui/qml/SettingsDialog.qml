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

    topPadding: theme.spacingL
    bottomPadding: theme.spacingM
    leftPadding: theme.spacingL
    rightPadding: theme.spacingL

    contentItem: ScrollView {
        id: scroll
        implicitWidth: 480
        implicitHeight: Math.min(contentCol.implicitHeight + theme.spacingM,
                                 root.parent ? root.parent.height - 120 : 540)
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

        ColumnLayout {
            id: contentCol
            width: scroll.availableWidth
            spacing: theme.spacingM

            // --- Dialog Title ---
            Label {
                text: root.title
                font.pixelSize: theme.titleSize
                font.weight: Font.DemiBold
                Layout.bottomMargin: theme.spacingXS
            }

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

            // --- Section: About ---
            Label {
                text: qsTr("About EXIF GUI Editor")
                font.pixelSize: theme.bodySize
                font.weight: Font.DemiBold
                opacity: theme.textSecondaryOpacity
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: qsTr("Version %1 (Build %2) • Built with Qt 6 & FluentWinUI3").arg(app.appVersion).arg(app.buildNumber)
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: qsTr("Total builds to date: %1").arg(app.buildNumber)
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
                Layout.alignment: Qt.AlignHCenter
            }
        }
    }
}
