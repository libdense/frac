import QtQuick

// frac's three boot stages, as a drafting sheet's title block under the boot
// splash: one cell for each FRAC-STAGE line the BIOS hook wrote before the
// splash started (default/initcpio/hooks/omarchy-softspace-bios, into
// /run/frac/boot-stages.log). A cell lists only what its line measured, and a
// key the line leaves out is left out here. The addressable ceiling is a
// reference dimension: it is drawn in parentheses, under the resident bytes on
// the same line, never as a measurement of its own. Without a frac line there
// are no cells, so a boot without frac draws the splash as before.
Item {
  id: plate

  // The log's text, and the splash's colors and font.
  property string text: ""
  property var colors
  property string fontFamily: ""

  readonly property var stages: parse(text)
  readonly property bool shown: stages.length > 0

  readonly property color ink: colors ? colors.foreground : "black"
  readonly property color pencil: colors ? Qt.tint(colors.background, Qt.alpha(colors.foreground, 0.56)) : "gray"
  readonly property color hairline: colors ? Qt.tint(colors.background, Qt.alpha(colors.foreground, 0.24)) : "gray"
  readonly property color error: colors ? colors.error : "red"

  readonly property int gutter: 24
  readonly property real cellWidth: (width - 2 * gutter) / 3
  readonly property int rowHeight: 15
  readonly property int rowSlots: 5

  readonly property var numerals: ["I", "II", "III"]
  readonly property var organs: ["KHET.NU", "MAAT.REN", "IB.KA"]
  readonly property var mottos: ["The vessel fills.", "The heart is weighed.", "The ka takes its house."]

  implicitWidth: 810
  implicitHeight: cells.implicitHeight

  // FRAC-STAGE <n> <VERB> key=value ..., one line a stage. A stage's latest
  // line wins, and anything else in the log is skipped.
  function parse(text) {
    const stages = []
    for (const line of String(text ?? "").split("\n")) {
      const words = line.trim().split(/\s+/)
      const number = parseInt(words[1], 10)
      if (words[0] !== "FRAC-STAGE" || !(number >= 1 && number <= 3)) continue
      const values = {}
      for (const word of words.slice(3)) {
        const at = word.indexOf("=")
        if (at > 0) values[word.slice(0, at)] = word.slice(at + 1)
      }
      stages[number - 1] = { number: number, verb: words[2] ?? "", values: values }
    }
    return stages.filter(stage => stage)
  }

  // 77594624 -> 77,594,624. Digits stay digits, however long, and anything
  // that isn't a whole number is shown as the line wrote it.
  function grouped(value) {
    const digits = String(value)
    return /^\d+$/.test(digits) ? digits.replace(/\B(?=(\d{3})+$)/g, ",") : digits
  }

  // 1000000000000000 -> (1.000 × 10¹⁵ B addressable)
  function reference(value) {
    const digits = String(value ?? "")
    if (!/^[1-9]\d*$/.test(digits)) return ""
    let exponent = digits.length - 1
    let mantissa = (Number(digits) / Math.pow(10, exponent)).toFixed(3)
    if (mantissa === "10.000") {
      exponent += 1
      mantissa = "1.000"
    }
    const superscript = "⁰¹²³⁴⁵⁶⁷⁸⁹"
    const power = String(exponent).split("").map(digit => superscript[digit]).join("")
    return "(" + mantissa + " × 10" + power + " B addressable)"
  }

  // A stage's cell rows, at most rowSlots: label and value, in plain words.
  function rows(stage) {
    const values = stage.values
    const out = []
    const add = (label, value) => {
      if (value !== undefined && value !== "") out.push({ label: label, value: value })
    }
    const count = key => values[key] === undefined ? undefined : grouped(values[key])
    const bytes = key => values[key] === undefined ? undefined : grouped(values[key]) + " B"
    if (stage.number === 1) {
      add("cavities", count("cavities"))
      add("particles", count("particles"))
      add("resident", bytes("resident_bytes"))
      add("interior erasure", values.interior_erasure)
      add("device", values.device === undefined ? undefined : values.device.replace(/_/g, " "))
    } else if (stage.number === 2) {
      add("merkle root", values.ren === undefined ? undefined : values.ren.slice(0, 12) + "…")
      add("resident", bytes("resident_bytes"))
      if (values.resident_bytes !== undefined) add("", reference(values.addressable_ref_bytes))
      if (values.decode_err !== undefined && values.uncompute_err !== undefined)
        add("decode · uncompute error", values.decode_err + " · " + values.uncompute_err)
      add("restore error", values.restore_abs_err)
    } else {
      add("resident", bytes("resident_bytes"))
      add("active pages", count("active_pages"))
      add("active cavities", count("active_cavities"))
      add("active particles", count("active_particles"))
      add("throughput", values.gbps === undefined ? undefined : values.gbps + " GB/s")
    }
    return out.slice(0, plate.rowSlots)
  }

  Row {
    id: cells
    x: (plate.width - width) / 2
    spacing: plate.gutter

    Repeater {
      model: plate.stages

      Column {
        id: cell

        required property var modelData
        readonly property int stage: modelData.number - 1
        readonly property var lines: plate.rows(modelData)
        readonly property string status: modelData.values.status ?? ""
        readonly property color statusColor: status === "pass" ? plate.ink : plate.error

        width: plate.cellWidth

        // The cell's top edge, drawn as a title block's heavier border.
        Rectangle {
          width: cell.width
          height: 2
          color: plate.ink
        }

        // Numeral, organ and verb, with the stage's own verdict stamped at the
        // right as an inspection mark.
        Item {
          width: cell.width
          height: 24

          Row {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10

            Text {
              text: plate.numerals[cell.stage] + " · " + plate.organs[cell.stage]
              textFormat: Text.PlainText
              font.family: plate.fontFamily
              font.pixelSize: 11
              font.letterSpacing: 1.5
              color: plate.ink
            }

            Text {
              text: cell.modelData.verb
              textFormat: Text.PlainText
              font.family: plate.fontFamily
              font.pixelSize: 11
              font.letterSpacing: 1.5
              color: plate.pencil
            }
          }

          Rectangle {
            visible: cell.status !== ""
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: stamp.implicitWidth + 10
            height: 15
            color: "transparent"
            border.width: 1
            border.color: cell.statusColor

            Text {
              id: stamp
              anchors.centerIn: parent
              anchors.horizontalCenterOffset: 0.75
              text: cell.status.toUpperCase()
              textFormat: Text.PlainText
              font.family: plate.fontFamily
              font.pixelSize: 9
              font.letterSpacing: 1.5
              color: cell.statusColor
            }
          }
        }

        // The motto, and how long the stage took where its line says.
        Item {
          width: cell.width
          height: 24

          Text {
            id: motto
            anchors.left: parent.left
            anchors.top: parent.top
            width: Math.min(implicitWidth, parent.width - took.implicitWidth - 12)
            text: plate.mottos[cell.stage]
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: plate.fontFamily
            font.pixelSize: 13
            color: plate.ink
          }

          Text {
            id: took
            anchors.right: parent.right
            anchors.baseline: motto.baseline
            text: cell.modelData.values.ms === undefined ? "" : cell.modelData.values.ms + " ms"
            textFormat: Text.PlainText
            font.family: plate.fontFamily
            font.pixelSize: 11
            color: plate.pencil
          }
        }

        // Every cell keeps rowSlots rows, so the cells end level.
        Item {
          width: cell.width
          height: plate.rowSlots * plate.rowHeight

          Repeater {
            model: cell.lines

            Item {
              id: line

              required property var modelData
              required property int index

              y: index * plate.rowHeight
              width: cell.width
              height: plate.rowHeight

              Text {
                id: label
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: line.modelData.label
                textFormat: Text.PlainText
                font.family: plate.fontFamily
                font.pixelSize: 11
                color: plate.pencil
              }

              Text {
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, line.width - (label.text ? label.implicitWidth + 12 : 0))
                horizontalAlignment: Text.AlignRight
                text: line.modelData.value
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: plate.fontFamily
                font.pixelSize: 11
                color: line.modelData.label ? plate.ink : plate.pencil
              }
            }
          }
        }

        Item {
          width: cell.width
          height: 6

          Rectangle {
            y: 5
            width: cell.width
            height: 1
            color: plate.hairline
          }
        }
      }
    }
  }
}
