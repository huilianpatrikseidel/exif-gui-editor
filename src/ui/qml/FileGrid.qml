import QtQuick
import QtQuick.Controls

// The file grid.
//
// A plain GridView over the C++ model, which recycles delegates itself - the
// reason the move to QML cost no performance work. Thumbnails come from
// ThumbnailImageProvider and load asynchronously, so only the tiles on screen
// are ever produced.
GridView {
    id: grid

    // The proxy, not the model: filtered rows are hidden, and the batch skips
    // exactly the same ones.
    model: app.visibleFiles
    cellWidth: 184
    cellHeight: 188
    clip: true
    focus: true
    boundsBehavior: Flickable.StopAtBounds

    ScrollBar.vertical: ScrollBar {}

    delegate: FileTile {
        width: grid.cellWidth - 8
        height: grid.cellHeight - 8
        selected: GridView.isCurrentItem
        onClicked: grid.currentIndex = index
    }

    // A busy strip rather than a spinner over the grid: rows are usable while
    // metadata is still arriving, and hiding them would be a lie.
    ProgressBar {
        anchors { left: parent.left; right: parent.right; top: parent.top }
        indeterminate: true
        visible: app.loading
        z: 1
    }
}
