import QtQuick
import QtCore
import org.kde.plasma.plasmoid

WallpaperItem {
    id: root
    Rectangle {
        anchors.fill: parent
        color: "#080808"
    }
    Image {
        id: frame
        anchors.fill: parent
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: false
        retainWhileLoading: true
    }
    Timer {
        interval: frame.source.toString() ? 50 : 600
        triggeredOnStart: true
        running: root.visible
        repeat: true
        onTriggered: {
            if (frame.status === Image.Loading) return
            const path = StandardPaths.locate(StandardPaths.RuntimeLocation, "asciispace/frame.bmp")
            frame.source = path.toString() ? path.toString() + "?t=" + Date.now() : ""
        }
    }
}
