import QtQuick

Item {
  // Keep the Mark component's color interface for compatibility.
  property color color
  width: 810
  height: 190
  Image {
    anchors.fill: parent
    source: "../../../icon.png"
    fillMode: Image.PreserveAspectFit
    smooth: true
  }
}
