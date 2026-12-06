import QtQuick
import QtQuick.Shapes

// Small icons drawn as shapes, so they look the same on every phone: Android's fonts
// don't always have ☀ ☾ ✓ ✕ (it showed an empty box for ☾). Drawn in a 24×24 box.
Item {
    id: glyph
    property string name        // "sun", "moon", "check" or "close"
    property color color: Theme.ink
    property real size: Theme.px(24)

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24
        height: 24
        anchors.centerIn: parent
        scale: glyph.size / 24
        preferredRendererType: Shape.CurveRenderer

        ShapePath {   // filled parts
            fillColor: glyph.color
            strokeColor: "transparent"
            PathSvg {
                path: glyph.name === "moon" ? "M21 12.79A9 9 0 1 1 11.21 3 7 7 0 0 0 21 12.79z"
                    : glyph.name === "sun" ? "M16.3 12a4.3 4.3 0 1 1-8.6 0a4.3 4.3 0 1 1 8.6 0z"
                    : ""
            }
        }
        ShapePath {   // lines
            fillColor: "transparent"
            strokeColor: glyph.color
            strokeWidth: 2.2
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg {
                path: glyph.name === "sun" ? "M12 1.8v2.4M12 19.8v2.4M1.8 12h2.4M19.8 12h2.4"
                                             + "M4.8 4.8l1.7 1.7M17.5 17.5l1.7 1.7M4.8 19.2l1.7-1.7M17.5 6.5l1.7-1.7"
                    : glyph.name === "check" ? "M4 12.5l5 5L20 6.5"
                    : glyph.name === "close" ? "M6 6l12 12M18 6L6 18"
                    : ""
            }
        }
    }
}
