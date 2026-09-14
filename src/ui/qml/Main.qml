import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQuick.Window

// The main window.
//
// Two states, in the shape Topaz uses: an empty landing screen until files are
// chosen, then the working view - grid of files on the left, options column on
// the right, Export pinned to the bottom of that column. Drops are accepted in
// both states, so more files can be added without going back.
ApplicationWindow {
    id: window
    width: 1280
    height: 820
    title: qsTr("EXIF GUI Editor")

    // Shown only once the chrome has taken over the frame. Setting up a window
    // that is already on screen leaves it briefly wearing the system caption.
    visible: false

    // Transparent so the Mica backdrop behind the window is what shows through.
    // Without QWindowKit the frame is Windows' own and this has to stay opaque,
    // or the window has no background at all.
    color: hasWindowKit ? "transparent" : palette.window

    Component.onCompleted: window.visible = true

    // The whole window is a drop target, not just the landing screen.
    DropArea {
        anchors.fill: parent
        onDropped: (drop) => {
            if (drop.hasUrls) app.openUrls(drop.urls)
        }
        onEntered: (drag) => { drag.accepted = drag.hasUrls }
    }

    // The window's own caption, and the Mica backdrop with it. Behind a Loader
    // because WindowChrome.qml imports QWindowKit, which is optional: naming it
    // in this file would mean this window fails to load without it, rather than
    // falling back to the system frame.
    Loader {
        id: chrome
        anchors { top: parent.top; left: parent.left; right: parent.right }
        active: hasWindowKit
        source: "WindowChrome.qml"
        z: 2
    }

    Connections {
        target: chrome.item
        function onOpenSettingsRequested() {
            settingsDialog.open()
        }
    }

    // Content sits on a Layer rather than straight on the backdrop. That is the
    // WinUI arrangement, and the reason text stays readable over what is,
    // underneath, a blurred photograph.
    Rectangle {
        anchors { top: chrome.bottom; left: parent.left; right: parent.right
                  bottom: parent.bottom }
        visible: hasWindowKit
        color: theme.layerFill

        // Subtle accent tint wash ("corzinha de leve") harmonizing with the Windows accent color
        Rectangle {
            anchors.fill: parent
            color: Qt.rgba(palette.highlight.r, palette.highlight.g, palette.highlight.b, theme.dark ? 0.05 : 0.03)
        }
    }

    StackLayout {
        anchors { top: chrome.bottom; left: parent.left; right: parent.right
                  bottom: parent.bottom }
        currentIndex: app.hasFiles ? 1 : 0

        EmptyDropView {}

        SplitView {
            orientation: Qt.Horizontal

            // Grid above, map below. The map is a pane rather than a dialog so
            // a pin can be dropped while the grid shows what it will change.
            SplitView {
                SplitView.fillWidth: true
                SplitView.minimumWidth: 400
                orientation: Qt.Vertical

                ColumnLayout {
                    SplitView.fillHeight: true
                    SplitView.minimumHeight: 200
                    spacing: theme.spacingXs
                    clip: true

                    FilterBar {
                        Layout.fillWidth: true
                        Layout.leftMargin: theme.spacingS
                        Layout.rightMargin: theme.spacingS
                        Layout.topMargin: theme.spacingXs
                        Layout.bottomMargin: theme.spacingXs
                    }

                    FileGrid {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                    }
                }

                // Loaded on demand: the QtLocation import pulls in the whole
                // mapping stack, and a user who never opens the map should not
                // pay for it - nor see the window fail to start if the module
                // is missing from an installation.
                Loader {
                    SplitView.preferredHeight: 320
                    SplitView.minimumHeight: 160
                    visible: app.mapVisible
                    active: app.mapVisible
                    source: "MapPanel.qml"

                    onStatusChanged: {
                        if (status === Loader.Error) app.reportMapUnavailable()
                    }
                }
            }

            OptionsColumn {
                SplitView.preferredWidth: 360
                SplitView.minimumWidth: 320
                SplitView.maximumWidth: 460
                clip: true
            }
        }
    }

    SettingsDialog {
        id: settingsDialog
    }

    footer: ToolBar {
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10

            Label {
                text: app.statusText
                opacity: theme.textSecondaryOpacity
                font.pixelSize: theme.captionSize
            }
            Item { Layout.fillWidth: true }
            Label {
                text: app.exifToolStatus
                ToolTip.visible: exifToolHover.hovered
                ToolTip.text: app.exifToolTooltip
                opacity: theme.textSecondaryOpacity
                font.pixelSize: theme.captionSize
                HoverHandler { id: exifToolHover }
            }
        }
    }

    // --- export flow ---------------------------------------------------------

    MessageDialog {
        id: confirmDialog
        title: qsTr("Write changes")
        text: app.exportConfirmation()
        buttons: MessageDialog.Yes | MessageDialog.Cancel
        onAccepted: app.startExport()
    }

    Dialog {
        id: progressDialog
        title: qsTr("Writing")
        modal: true
        closePolicy: Popup.NoAutoClose
        anchors.centerIn: parent
        width: 420
        standardButtons: Dialog.Cancel
        onRejected: app.cancelExport()
        visible: app.exporting

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                elide: Text.ElideMiddle
                text: app.exportCurrentFile.length > 0
                      ? qsTr("Writing %1 of %2 — %3")
                            .arg(app.exportDone + 1).arg(app.exportTotal)
                            .arg(app.exportCurrentFile)
                      : qsTr("Preparing…")
            }

            ProgressBar {
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, app.exportTotal)
                value: app.exportDone
            }

            // Only for files big enough that the batch bar would sit still.
            // A 9.8 GB rewrite is a minute during which nothing else moves.
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                visible: app.exportFileFraction >= 0

                Label {
                    text: qsTr("This file: %1%").arg(
                              Math.round(app.exportFileFraction * 100))
                    font.pixelSize: theme.captionSize
                    opacity: theme.textSecondaryOpacity
                }
                ProgressBar {
                    Layout.fillWidth: true
                    from: 0; to: 1
                    value: app.exportFileFraction
                }
            }
        }
    }

    MessageDialog {
        id: resultDialog
        title: qsTr("Export finished")
    }

    MessageDialog {
        id: problemDialog
    }

    Connections {
        target: app
        function onExportFinished(summary, hadFailures) {
            // A clean run does not deserve a dialog to dismiss; only failures do.
            if (hadFailures) {
                resultDialog.text = summary
                resultDialog.open()
            }
        }
        function onProblem(title, message) {
            problemDialog.title = title
            problemDialog.text = message
            problemDialog.open()
        }
    }

    function requestExport() {
        confirmDialog.text = app.exportConfirmation()
        confirmDialog.open()
    }
}
