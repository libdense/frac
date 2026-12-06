import QtQuick
import Quickshell
import Quickshell.Io

// Event-driven Softspace Cavity Status Indicator for Omarchy Quickshell
// Watches the boundary receipt/state file via FileView (`watchChanges: true`) with zero polling timers.
Item {
  id: root

  readonly property string omarchyPath: Quickshell.env("OMARCHY_PATH")
  readonly property string statePath: Quickshell.env("XDG_RUNTIME_DIR") + "/frac-softspace-status.json"
  property string merkleShort: "unsealed"
  property int hilbertSites: 4096
  property bool zeroDrift: true

  implicitWidth: label.implicitWidth + 16
  implicitHeight: 24

  FileView {
    id: statusFile
    path: root.statePath
    watchChanges: true
    onFileChanged: reload()
    onLoaded: {
      try {
        const parsed = JSON.parse(text())
        if (parsed.merkle_root) {
          root.merkleShort = parsed.merkle_root.slice(0, 8)
        }
        if (parsed.restore_byte_delta !== undefined) {
          root.zeroDrift = (parsed.restore_byte_delta === 0)
        }
      } catch (e) {
      }
    }
  }

  Text {
    id: label
    anchors.centerIn: parent
    text: "frac:" + root.merkleShort + (root.zeroDrift ? " [0-drift]" : " [overlay]")
    font.pixelSize: 12
  }
}
