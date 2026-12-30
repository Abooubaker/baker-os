import QtQuick
import Quickshell.Io

Item {
  id: root
  property var bar
  property string moduleName
  property var settings
  property string usage: "—"
  implicitWidth: label.implicitWidth + 12
  implicitHeight: bar ? bar.barSize : 26
  FileView {
    id: memory
    path: "/proc/meminfo"
    onLoaded: {
      const data = text()
      const total = /MemTotal:\s+(\d+)/.exec(data)
      const free = /MemAvailable:\s+(\d+)/.exec(data)
      if (total && free && Number(total[1]) > 0)
        root.usage = Math.round(100 * (1 - free[1] / total[1])) + "%"
    }
  }
  Timer {
    interval: 2000
    running: root.visible
    repeat: true
    onTriggered: memory.reload()
  }
  Text {
    id: label
    anchors.centerIn: parent
    text: "RAM " + root.usage
    color: root.bar ? root.bar.barForeground : "white"
    font.family: root.bar ? root.bar.fontFamily : "monospace"
    font.pixelSize: 12
  }
  MouseArea {
    anchors.fill: parent
    cursorShape: Qt.PointingHandCursor
    onClicked: if (root.bar) root.bar.run("omarchy-launch-or-focus-tui btop")
  }
}
