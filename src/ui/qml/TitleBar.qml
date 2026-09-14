import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
// For WindowAgent.Minimize and friends. Without this import the enum is a
// plain ReferenceError, the registrations below silently abort, and the
// buttons end up as ordinary title bar - draggable, and deaf to clicks.
import QWindowKit 1.0

// The window's own title bar.
//
// The system one has to go for Mica: the backdrop is composited behind the
// window, and Qt cannot present a transparent client area over it without
// QWindowKit taking over the frame. What QWindowKit does *not* do is draw a
// caption, so this is it.
//
// Nothing here reimplements dragging or snapping. The strip is handed to the
// agent with setTitleBar, and each button with setSystemButton, so Windows
// still owns the gestures - including the Snap Layouts flyout that appears when
// the pointer rests on the maximise button, which only works because that
// button is registered rather than merely drawn.
Item {
    id: root

    required property Window window
    required property var agent

    signal openSettingsRequested()

    implicitHeight: 40

    // Deliberately no background: this strip is where the backdrop shows, as it
    // does in File Explorer and Settings.

    // Registration is called by the window once the agent is set up, not from
    // Component.onCompleted here. Children complete before the root window does,
    // and until setup() runs the agent has no context to register anything with.
    function registerWithAgent() {
        agent.setTitleBar(root)
        agent.setHitTestVisible(settingsButton, true)
        agent.setSystemButton(WindowAgent.Minimize, minimiseButton)
        agent.setSystemButton(WindowAgent.Maximize, maximiseButton)
        agent.setSystemButton(WindowAgent.Close, closeButton)
    }

    Rectangle {
        anchors.fill: parent
        color: theme.dark ? Qt.rgba(0.09, 0.11, 0.14, 0.35) : Qt.rgba(0.96, 0.97, 0.99, 0.35)

        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(palette.highlight.r, palette.highlight.g, palette.highlight.b, theme.dark ? 0.04 : 0.02)
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        z: 1

        Item { Layout.preferredWidth: theme.spacingM }

        Label {
            text: root.window.title
            font.pixelSize: theme.captionSize
            opacity: theme.textSecondaryOpacity
            Layout.alignment: Qt.AlignVCenter
        }

        Item { Layout.fillWidth: true; Layout.fillHeight: true }

        CaptionButton {
            id: settingsButton
            iconSource: "qrc:/icons/settings.svg"
            fontSize: 16
            accessibleName: qsTr("Settings")
            onTriggered: root.openSettingsRequested()
        }
        CaptionButton {
            id: minimiseButton
            iconSource: "qrc:/icons/minimize.svg"
            fontSize: 12
            accessibleName: qsTr("Minimise")
            onTriggered: root.window.showMinimized()
        }
        CaptionButton {
            id: maximiseButton
            iconSource: root.window.visibility === Window.Maximized ? "qrc:/icons/restore.svg" : "qrc:/icons/maximize.svg"
            fontSize: 12
            accessibleName: root.window.visibility === Window.Maximized
                            ? qsTr("Restore") : qsTr("Maximise")
            onTriggered: root.toggleMaximised()
        }
        CaptionButton {
            id: closeButton
            iconSource: "qrc:/icons/close.svg"
            fontSize: 12
            accessibleName: qsTr("Close")
            danger: true
            onTriggered: root.window.close()
        }
    }

    function toggleMaximised() {
        if (window.visibility === Window.Maximized) window.showNormal()
        else window.showMaximized()
    }
}
