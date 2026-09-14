import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Configures the JPEG watermark stamped during export.
ColumnLayout {
    id: root
    spacing: theme.spacingS

    CheckBox {
        id: enabledBox
        text: qsTr("Stamp watermark on JPEGs")
        checked: app.watermarkEnabled
        onCheckedChanged: app.watermarkEnabled = checked
    }

    ColumnLayout {
        visible: enabledBox.checked
        Layout.fillWidth: true
        Layout.leftMargin: theme.spacingXl
        spacing: theme.spacingS

        Label {
            text: qsTr("Text template")
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
        }

        TextField {
            id: textField
            Layout.fillWidth: true
            text: app.watermarkText
            placeholderText: qsTr("e.g. {date} - {caption}")
            onTextChanged: app.watermarkText = text
        }

        Flow {
            Layout.fillWidth: true
            spacing: theme.spacingXs

            Label {
                text: qsTr("Insert:")
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
                anchors.verticalCenter: parent.verticalCenter
            }
            Button {
                text: "{date}"
                flat: true
                font.pixelSize: theme.captionSize
                implicitHeight: 26
                onClicked: textField.insert(textField.cursorPosition, "{date}")
            }
            Button {
                text: "{time}"
                flat: true
                font.pixelSize: theme.captionSize
                implicitHeight: 26
                onClicked: textField.insert(textField.cursorPosition, "{time}")
            }
            Button {
                text: "{caption}"
                flat: true
                font.pixelSize: theme.captionSize
                implicitHeight: 26
                onClicked: textField.insert(textField.cursorPosition, "{caption}")
            }
            Button {
                text: "{copyright}"
                flat: true
                font.pixelSize: theme.captionSize
                implicitHeight: 26
                onClicked: textField.insert(textField.cursorPosition, "{copyright}")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: theme.spacingM

            ColumnLayout {
                Layout.fillWidth: true
                spacing: theme.spacingXs
                Label {
                    text: qsTr("Position")
                    font.pixelSize: theme.captionSize
                    opacity: theme.textSecondaryOpacity
                }
                ComboBox {
                    Layout.fillWidth: true
                    model: [
                        qsTr("Bottom-Right"),
                        qsTr("Bottom-Left"),
                        qsTr("Top-Right"),
                        qsTr("Top-Left"),
                        qsTr("Center")
                    ]
                    currentIndex: app.watermarkPosition
                    onActivated: app.watermarkPosition = currentIndex
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: theme.spacingXs
                Label {
                    text: qsTr("Size: ") + sizeSlider.value + "%"
                    font.pixelSize: theme.captionSize
                    opacity: theme.textSecondaryOpacity
                }
                Slider {
                    id: sizeSlider
                    Layout.fillWidth: true
                    from: 1
                    to: 8
                    stepSize: 1
                    value: app.watermarkSizePercent
                    onMoved: app.watermarkSizePercent = value
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: theme.spacingXs

            Label {
                text: qsTr("Opacity: ") + Math.round(opacitySlider.value * 100) + "%"
                font.pixelSize: theme.captionSize
                opacity: theme.textSecondaryOpacity
            }
            Slider {
                id: opacitySlider
                Layout.fillWidth: true
                from: 0.2
                to: 1.0
                stepSize: 0.05
                value: app.watermarkOpacity
                onMoved: app.watermarkOpacity = value
            }
        }

        CheckBox {
            Layout.fillWidth: true
            text: qsTr("Contrast shadow")
            checked: app.watermarkDropShadow
            onCheckedChanged: app.watermarkDropShadow = checked
        }

        Label {
            Layout.fillWidth: true
            text: qsTr("Watermarks are stamped directly onto JPEG photos. Original EXIF and metadata are preserved.")
            wrapMode: Text.WordWrap
            font.pixelSize: theme.captionSize
            opacity: theme.textTertiaryOpacity
        }
    }
}
