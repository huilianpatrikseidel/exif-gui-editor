import QtQuick
import QtQuick.Window
import QWindowKit 1.0

// Everything that needs QWindowKit, kept in one file so a Loader can hold it.
//
// The import is the whole reason for the separation. A QML import is resolved
// when the file is parsed, not when the type is used, so naming QWindowKit
// anywhere in Main.qml would stop the window loading at all on a build without
// the dependency - the same reason MapPanel.qml is kept apart from QtLocation.
Item {
    id: root

    // The attached property rather than plumbing: a Loader cannot assign a
    // required property, and this is already the window the item sits in.
    readonly property Window hostWindow: Window.window
    signal openSettingsRequested()

    implicitHeight: titleBar.implicitHeight

    WindowAgent {
        id: agent
    }

    TitleBar {
        id: titleBar
        anchors.fill: parent
        window: root.hostWindow
        agent: agent
        onOpenSettingsRequested: root.openSettingsRequested()
    }

    function updateBackdrop() {
        const b = (typeof app !== "undefined" && app.backdrop) ? app.backdrop : "acrylic"
        if (b === "none") {
            agent.setWindowAttribute("dwm-blur", false)
            agent.setWindowAttribute("acrylic-material", false)
            agent.setWindowAttribute("mica", false)
            agent.setWindowAttribute("mica-alt", false)
            if (root.hostWindow) root.hostWindow.color = palette.window
        } else if (b === "mica") {
            if (root.hostWindow) root.hostWindow.color = "transparent"
            agent.setWindowAttribute("dwm-blur", false)
            agent.setWindowAttribute("acrylic-material", false)
            agent.setWindowAttribute("mica-alt", false)
            agent.setWindowAttribute("mica", true)
        } else if (b === "mica-alt") {
            if (root.hostWindow) root.hostWindow.color = "transparent"
            agent.setWindowAttribute("dwm-blur", false)
            agent.setWindowAttribute("acrylic-material", false)
            agent.setWindowAttribute("mica", false)
            agent.setWindowAttribute("mica-alt", true)
        } else {
            // "acrylic" (default) - frosted glass blur behind the window
            if (root.hostWindow) root.hostWindow.color = "transparent"
            agent.setWindowAttribute("mica", false)
            agent.setWindowAttribute("mica-alt", false)
            var ok = agent.setWindowAttribute("acrylic-material", true)
            if (!ok) {
                agent.setWindowAttribute("dwm-blur", true)
            }
        }
    }

    Component.onCompleted: {
        agent.setup(root.hostWindow)
        // Only now: setup() is what creates the agent's context, and the title
        // bar has nothing to register with before it exists.
        titleBar.registerWithAgent()
        agent.setWindowAttribute("dark-mode", theme.dark)
        root.updateBackdrop()
    }

    // The scheme can change while the app is open, and the frame DWM draws does
    // not follow Qt's palette on its own.
    Connections {
        target: theme
        function onSchemeChanged() {
            agent.setWindowAttribute("dark-mode", theme.dark)
            root.updateBackdrop()
        }
    }

    Connections {
        target: (typeof app !== "undefined") ? app : null
        function onBackdropChanged() {
            root.updateBackdrop()
        }
    }
}
