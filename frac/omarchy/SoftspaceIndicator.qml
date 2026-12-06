import QtQuick
import Quickshell
import Quickshell.Io

// Event-driven Krater / Ren Status Indicator for frac Quickshell
// Watches the Djehuty state file via FileView (`watchChanges: true`) with zero polling timers.
Item {
  id: root

  readonly property string omarchyPath: Quickshell.env("OMARCHY_PATH")
  readonly property string statePath: Quickshell.env("XDG_RUNTIME_DIR") + "/frac-softspace-status.json"
  property string renShort: "unsealed"
  property int hilbertSites: 4096
  property bool maatZeroDrift: true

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
          root.renShort = parsed.merkle_root.slice(0, 8)
        }
        if (parsed.restore_byte_delta !== undefined) {
          root.maatZeroDrift = (parsed.restore_byte_delta === 0)
        }
      } catch (e) {
      }
    }
  }

  Text {
    id: label
    anchors.centerIn: parent
    text: "krater:" + root.renShort + (root.maatZeroDrift ? " [maat:0]" : " [ba:delta]")
    font.pixelSize: 12
  }
}
