import QtQuick
import QtQuick.Controls
import QtLocation
import QtPositioning

// The map: where the batch is, and where a pin puts the files that have no
// position of their own.
//
// Tiles come from OpenStreetMap over the network - the only part of this app
// that needs one. It is built to degrade rather than to fail: with no
// connection the tiles stay blank and everything that matters still works, since
// the markers, the pin and the place names are all computed locally. There is
// deliberately no "offline" banner, because there is nothing honest to hang one
// on: a failed tile fetch does not set Map.error, so any such banner would be
// guessing.
Item {
    id: root

    Plugin {
        id: osmPlugin
        name: "osm"

        // OSM's tile policy asks for a User-Agent identifying the application.
        PluginParameter { name: "osm.useragent"; value: "ExifGuiEditor/1.0 (desktop)" }

        // Qt asks maps-redirect.qt.io which providers to use, and for Street Map
        // it answers Thunderforest - whose tiles arrive watermarked "API Key
        // Required" across the whole map. Disabling the repository does not help
        // either: the plugin's built-in fallback is Thunderforest too. The only
        // way to plain OSM tiles is to name the host, which also makes the
        // custom type the one to select below.
        PluginParameter { name: "osm.mapping.providersrepository.disabled"; value: true }
        PluginParameter {
            name: "osm.mapping.custom.host"
            value: "https://tile.openstreetmap.org/"
        }
        // No leading "©" here: Qt renders "Map © " itself and the two would
        // print as "Map © © OpenStreetMap contributors".
        PluginParameter {
            name: "osm.mapping.custom.mapcopyright"
            value: "OpenStreetMap contributors"
        }
        PluginParameter { name: "osm.mapping.highdpi_tiles"; value: false }
        PluginParameter { name: "osm.mapping.cache.directory"; value: AppController.mapCacheDirectory }
    }

    Map {
        id: mapView
        anchors.fill: parent
        plugin: osmPlugin
        zoomLevel: 12
        copyrightsVisible: true

        // Santa Maria until the files say otherwise, so the map is never a grey
        // square over the Atlantic on first open.
        center: QtPositioning.coordinate(-29.6883, -53.8083)

        Component.onCompleted: {
            for (let i = 0; i < supportedMapTypes.length; i++) {
                if (supportedMapTypes[i].name.toLowerCase().indexOf("custom") >= 0) {
                    activeMapType = supportedMapTypes[i]
                    break
                }
            }
            root.recenter()
        }

        // One marker per distinct position rather than per file: the model
        // groups them, so a folder of three thousand photos from one town is a
        // handful of items instead of three thousand.
        MapItemView {
            model: app.mapMarkers
            delegate: MapQuickItem {
                required property var modelData
                coordinate: QtPositioning.coordinate(modelData.latitude, modelData.longitude)
                anchorPoint.x: marker.width / 2
                anchorPoint.y: marker.height / 2
                sourceItem: Rectangle {
                    id: marker
                    width: 16; height: 16; radius: width / 2
                    // Blue for a position the file already had, the highlight
                    // colour for one this batch is about to write.
                    // Attention for a position the file already has, the accent
                    // for one this batch is about to write.
                    color: modelData.pending ? palette.highlight : theme.attention
                    border.color: theme.textOnAccent
                    border.width: 2

                    ToolTip.visible: markerHover.hovered
                    ToolTip.text: modelData.place.length > 0
                                  ? qsTr("%1 — %n file(s)", "", modelData.files)
                                        .arg(modelData.place)
                                  : qsTr("%n file(s)", "", modelData.files)
                    HoverHandler { id: markerHover }
                }
            }
        }

        // The pin itself, drawn above the markers.
        MapQuickItem {
            visible: app.hasPin
            coordinate: QtPositioning.coordinate(app.pinLatitude, app.pinLongitude)
            anchorPoint.x: pin.width / 2
            anchorPoint.y: pin.height          // the point of the drop, not its middle
            sourceItem: Item {
                id: pin
                width: 22; height: 30
                Rectangle {
                    width: 20; height: 20; radius: width / 2
                    anchors.horizontalCenter: parent.horizontalCenter
                    color: theme.critical
                    border.color: theme.textOnAccent
                    border.width: 3
                }
                Rectangle {
                    width: 3; height: 12
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom }
                    color: theme.critical
                }
            }
        }

        // Dragging the map must not drop a pin, so this reacts to a tap rather
        // than to a press.
        TapHandler {
            onTapped: (event) => {
                const where = mapView.toCoordinate(event.position)
                if (where.isValid) app.setPin(where.latitude, where.longitude)
            }
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (event) => {
                mapView.zoomLevel = Math.max(
                    2, Math.min(19, mapView.zoomLevel + (event.angleDelta.y > 0 ? 0.5 : -0.5)))
            }
        }

        DragHandler {
            target: null
            onTranslationChanged: (delta) => mapView.pan(-delta.x, -delta.y)
        }
    }

    // --- overlay ------------------------------------------------------------

    Label {
        anchors { top: parent.top; left: parent.left; margins: theme.spacingS }
        visible: app.hasPin
        padding: theme.spacingS
        font.pixelSize: theme.captionSize
        text: app.pinPlaceName.length > 0
              ? qsTr("Pin: %1").arg(app.pinPlaceName)
              : qsTr("Pin: %1, %2").arg(app.pinLatitude.toFixed(5))
                                   .arg(app.pinLongitude.toFixed(5))
        // An overlay is a surface, so it takes the surface radius rather than
        // the control one.
        background: Rectangle {
            color: palette.window
            opacity: 0.85
            radius: theme.surfaceRadius
            border.color: theme.cardStroke
            border.width: 1
        }
    }

    // Given a background of its own: a flat button over map tiles is a few
    // grey words on a road, unreadable at any zoom.
    Rectangle {
        anchors { top: parent.top; right: parent.right; margins: theme.spacingS }
        width: buttons.width + theme.spacingM
        height: buttons.height + theme.spacingM
        radius: theme.surfaceRadius
        color: palette.window
        opacity: 0.92
        border.color: theme.cardStroke
        border.width: 1

        Row {
            id: buttons
            anchors.centerIn: parent
            spacing: theme.spacingS

            Button {
                text: qsTr("Fit to files")
                enabled: app.mapMarkers.length > 0
                onClicked: root.recenter()
            }
            Button {
                text: qsTr("Remove pin")
                enabled: app.hasPin
                onClicked: app.clearPin()
            }
        }
    }

    function recenter() {
        const center = app.mapStartCenter()
        if (center.length === 2) {
            mapView.center = QtPositioning.coordinate(center[0], center[1])
        }
    }

    // Re-centre when files arrive, but never while a pin is being placed: the
    // map jumping out from under the cursor is worse than an off-centre view.
    Connections {
        target: app
        function onStateChanged() {
            if (!app.hasPin && mapView.mapReady) root.recenter()
        }
    }
}
