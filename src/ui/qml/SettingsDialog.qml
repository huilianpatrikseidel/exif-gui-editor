import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs

// Settings dialog for user preferences (Theme, Language, ExifTool, Geocoding).
Dialog {
    id: root

    title: qsTr("Settings")
    header: null
    modal: true
    dim: true

    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)
    width: Math.min(560, parent.width - 32)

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
        implicitWidth: 500
        implicitHeight: Math.min(contentCol.implicitHeight + theme.spacingM,
                                 root.parent ? root.parent.height - 120 : 600)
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
                Layout.bottomMargin: theme.spacingXs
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

                Label {
                    text: qsTr("Window Backdrop")
                    font.pixelSize: theme.bodySize
                }
                ComboBox {
                    id: backdropCombo
                    Layout.fillWidth: true
                    font.pixelSize: theme.bodySize
                    model: [qsTr("Mica Alt (Fluent Tabbed)"), qsTr("Mica (Wallpaper)"), qsTr("Acrylic (Frosted Glass)"), qsTr("DWM Blur"), qsTr("Solid (Opaque)")]
                    currentIndex: {
                        const b = app.backdrop
                        if (b === "mica") return 1
                        if (b === "acrylic") return 2
                        if (b === "blur") return 3
                        if (b === "none") return 4
                        return 0
                    }
                    onActivated: {
                        if (currentIndex === 1) app.backdrop = "mica"
                        else if (currentIndex === 2) app.backdrop = "acrylic"
                        else if (currentIndex === 3) app.backdrop = "blur"
                        else if (currentIndex === 4) app.backdrop = "none"
                        else app.backdrop = "mica-alt"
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
                text: qsTr("License: GNU Lesser General Public License v3 (LGPL v3)")
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
                Layout.alignment: Qt.AlignHCenter
            }

            // --- ExifTool Attribution Card ---
            Rectangle {
                Layout.fillWidth: true
                radius: theme.controlRadius
                color: theme.cardFill
                border.color: theme.cardStroke
                border.width: 1
                implicitHeight: exifToolCol.implicitHeight + theme.spacingM * 2

                ColumnLayout {
                    id: exifToolCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: theme.spacingM
                    spacing: theme.spacingXs

                    Label {
                        text: qsTr("Powered by ExifTool by Phil Harvey")
                        font.pixelSize: theme.bodySize
                        font.weight: Font.DemiBold
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: "Copyright © 2003–2026 Phil Harvey"
                        font.pixelSize: theme.captionSize
                        opacity: theme.textSecondaryOpacity
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Label {
                        text: qsTr("ExifTool is open-source software distributed under the Perl Artistic License or GNU GPL.")
                        font.pixelSize: theme.captionSize
                        opacity: theme.textSecondaryOpacity
                        wrapMode: Text.WordWrap
                        horizontalAlignment: Text.AlignHCenter
                        Layout.fillWidth: true
                    }
                }
            }

            // --- Section: Third-Party Dependencies & Licenses ---
            Label {
                text: qsTr("Third-Party Licenses & Dependencies")
                font.pixelSize: theme.bodySize
                font.weight: Font.DemiBold
                opacity: theme.textSecondaryOpacity
                Layout.topMargin: theme.spacingXs
            }

            Rectangle {
                Layout.fillWidth: true
                radius: theme.controlRadius
                color: theme.cardFill
                border.color: theme.cardStroke
                border.width: 1
                implicitHeight: depsCol.implicitHeight + theme.spacingM * 2

                ColumnLayout {
                    id: depsCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: theme.spacingM
                    spacing: theme.spacingS

                    // ExifTool
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: theme.spacingS
                        Label {
                            text: "ExifTool (Phil Harvey)"
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Artistic License / GNU GPL"
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: theme.divider
                    }

                    // Qt Framework 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: theme.spacingS
                        Label {
                            text: "Qt Framework 6 (The Qt Company Ltd.)"
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "GNU LGPL v3"
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: theme.divider
                    }

                    // QWindowKit
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: theme.spacingS
                        Label {
                            text: "QWindowKit (Zhiyi Zhang, Chen Jx)"
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "Apache License 2.0"
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: theme.divider
                    }

                    // Noto Sans
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: theme.spacingS
                        Label {
                            text: "Noto Sans Font (Google LLC)"
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "SIL Open Font License 1.1"
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 1
                        color: theme.divider
                    }

                    // OpenStreetMap
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: theme.spacingS
                        Label {
                            text: "OpenStreetMap (OSM contributors)"
                            font.pixelSize: theme.captionSize
                            font.weight: Font.DemiBold
                            Layout.fillWidth: true
                        }
                        Label {
                            text: "ODbL 1.0"
                            font.pixelSize: theme.captionSize
                            opacity: theme.textSecondaryOpacity
                        }
                    }
                }
            }
        }
    }
}
