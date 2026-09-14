import QtQuick
import QtQuick.Effects

Item {
    id: root

    property alias source: img.source
    property color color: palette.text
    property alias fillMode: img.fillMode

    implicitWidth: 16
    implicitHeight: 16

    Image {
        id: img
        anchors.fill: parent
        sourceSize.width: Math.max(32, Math.round(root.width * 2))
        sourceSize.height: Math.max(32, Math.round(root.height * 2))
        fillMode: Image.PreserveAspectFit
        visible: false
    }

    MultiEffect {
        anchors.fill: img
        source: img
        colorization: 1.0
        colorizationColor: root.color
    }
}
