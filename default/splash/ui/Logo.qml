import QtQuick
import QtQuick.Shapes

// The frac lockup from logo.svg: the mark (the Gray-code seam of the cavity
// cube in Schlegel view, opened at one rim edge as the fixed boundary cut) and
// the monoline wordmark drawn in the same 34-unit stroke. It is one flat ink in
// the theme's splash accent, with no shading. Two thirds of the 1215x285 source
// gives the 810x190 box the splash and the startup cover centre.
Item {
  id: logo

  property color color

  width: 810
  height: 190

  readonly property string wordmarkPath: "M416.617 103.942L416.617 29.460A0.000 0.000 0 0 0 416.617 29.460L359.566 86.511A47.656 47.656 0 0 1 325.868 100.469L239.624 100.469A47.656 47.656 0 0 1 205.926 86.511L148.875 29.460A0.000 0.000 0 0 0 148.875 29.460L148.875 255.540A0.000 0.000 0 0 0 148.875 255.540L205.926 198.489A47.656 47.656 0 0 1 239.624 184.531L325.868 184.531A47.656 47.656 0 0 1 359.566 198.489L416.617 255.540A0.000 0.000 0 0 0 416.617 255.540L416.617 181.058A14.7302 14.7302 0 0 1 446.078 181.058L446.078 255.540A29.460 29.460 0 0 1 395.786 276.371L338.735 219.320A18.196 18.196 0 0 0 325.868 213.991L239.624 213.991A18.196 18.196 0 0 0 226.757 219.320L169.706 276.371A29.460 29.460 0 0 1 119.414 255.540L119.414 29.460A29.460 29.460 0 0 1 169.706 8.629L226.757 65.680A18.196 18.196 0 0 0 239.624 71.009L325.868 71.009A18.196 18.196 0 0 0 338.735 65.680L395.786 8.629A29.460 29.460 0 0 1 446.078 29.460L446.078 103.942A14.7302 14.7302 0 0 1 416.617 103.942ZM552.655 199.261L552.655 62.387A62.387 62.387 0 0 1 615.041 0L633.238 0A14.7302 14.7302 0 0 1 633.238 29.460L615.041 29.460A32.926 32.926 0 0 0 582.115 62.387L582.115 199.261A14.7302 14.7302 0 0 1 552.655 199.261ZM537.925 71.009L615.041 71.009A14.7302 14.7302 0 0 1 615.041 100.470L537.925 100.470A14.7302 14.7302 0 0 1 537.925 71.009ZM677.428 199.261L677.428 133.396A62.387 62.387 0 0 1 739.815 71.009L751.079 71.009A14.7302 14.7302 0 0 1 751.079 100.470L739.815 100.470A32.926 32.926 0 0 0 706.888 133.396L706.888 199.261A14.7302 14.7302 0 0 1 677.428 199.261ZM908.790 199.261L908.790 85.739A14.7302 14.7302 0 0 1 938.251 85.739L938.251 199.261A14.7302 14.7302 0 0 1 908.790 199.261ZM1070.046 113.948A42.030 42.030 0 0 0 997.172 142.500A42.030 42.030 0 0 0 1070.046 171.052A14.7302 14.7302 0 0 1 1091.665 191.065A71.491 71.491 0 0 1 967.711 142.500A71.491 71.491 0 0 1 1091.665 93.935A14.7302 14.7302 0 0 1 1070.046 113.948ZM938.251 142.500A71.491 71.491 0 0 1 795.269 142.500A71.491 71.491 0 0 1 938.251 142.500ZM908.790 142.500A42.030 42.030 0 0 0 824.730 142.500A42.030 42.030 0 0 0 908.790 142.500Z"

  Shape {
    width: logo.width
    height: logo.height
    // The lockup is curves, not the old pixel grid: the curve renderer smooths
    // them on the GPU and the software backend falls back to antialiased paths.
    preferredRendererType: Shape.CurveRenderer
    antialiasing: true

    ShapePath {
      fillColor: logo.color
      strokeColor: "transparent"
      // Strokes overlap where letters join (the f's crossbar, the a's stem), so
      // the outline relies on nonzero winding; the a's bowl is wound backwards.
      fillRule: ShapePath.WindingFill
      scale: Qt.size(logo.width / 1215, logo.height / 285)

      PathSvg {
        path: logo.wordmarkPath
      }
    }
  }
}
