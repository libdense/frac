# frac lockup: the mark and a monoline "frac" in the same stroke language.
#
#   python3 frac_lockup.py logo.svg [fill]   # writes logo.svg, prints Logo.qml's path
#
# Typographic frame (y up, baseline 0, units = mark units at the 512 canvas):
#   stroke 34; x-height 165 = the mark's waist (2 x 65.507 + 34); bowls share the
#   waist radius 65.507; the mark is centred on the x-height so it spans
#   descender to ascender; the c's aperture is the mark's cut (55 visible).
import math, sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import frac_mark as M

W = M.W; H = W / 2
XH = 2 * 65.507 + W                     # 165.014 x-height (ink)
RB = (XH - W) / 2                       # 65.507 bowl centreline radius (= waist half-size)
XM = XH / 2                             # x-height centre line

def mark_contour_prims():
  pts = M.seam_points(); prims = M.corners(pts, M.R_C)
  return prims

def bbox_of(prims, w=W):
  return M.ink_bbox(prims, w)

def tf(prims, sx, dx, dy):
  """Transform screen-space prims (y down) by uniform scale sx and offset."""
  def p(q): return (q[0]*sx + dx, q[1]*sx + dy)
  out = []
  for q in prims:
    if q[0] == 'L': out.append(('L', p(q[1]), p(q[2])))
    else: out.append(('A', p(q[1]), q[2]*sx, p(q[3]), p(q[4]), q[5]))
  return out

def poly_stroke(pts_up, R):
  """Polyline in typographic coords (y up) with fillet radius R -> screen prims (y down, baseline at 0)."""
  pts = [(x, -y) for x, y in pts_up]
  return M.corners(pts, R) if len(pts) > 2 else [('L', pts[0], pts[1])]

def arc_prims(cx, cy_up, r, a0, a1):
  """Arc on a circle (typographic angles, CCW positive, y up) from a0 to a1 (a1 > a0), split < 180deg."""
  out = []; n = max(1, math.ceil((a1 - a0) / math.radians(170)))
  for k in range(n):
    t0 = a0 + (a1 - a0) * k / n; t1 = a0 + (a1 - a0) * (k + 1) / n
    p0 = (cx + r*math.cos(t0), -(cy_up + r*math.sin(t0))); p1 = (cx + r*math.cos(t1), -(cy_up + r*math.sin(t1)))
    out.append(('A', (cx, -cy_up), r, p0, p1, 0))       # CCW in y-up == counter-clockwise on screen -> sweep 0
  return out

def ring_d(cx, cy_up, r, h, fmt):
  """Full ring: outer clockwise, inner counter-clockwise (nonzero leaves the hole)."""
  ro, ri = r + h, r - h; y = -cy_up
  return (f"M{fmt((cx + ro, y))}A{ro:.3f} {ro:.3f} 0 0 1 {fmt((cx - ro, y))}A{ro:.3f} {ro:.3f} 0 0 1 {fmt((cx + ro, y))}Z"
          f"M{fmt((cx + ri, y))}A{ri:.3f} {ri:.3f} 0 0 0 {fmt((cx - ri, y))}A{ri:.3f} {ri:.3f} 0 0 0 {fmt((cx + ri, y))}Z")

def letters(x0, params):
  """Return (list of stroke-prim lists, list of ring specs, advance end x). x0 = left ink edge of f."""
  P = params; strokes = []; rings = []
  # f: crossbar on the x-height, stem + hook (quarter arc R_f) + stub
  asc = P["asc"] - H                                     # ascender centreline
  f_stem = x0 + H + P["f_bar_left"]
  strokes.append(poly_stroke([(f_stem, H), (f_stem, asc), (f_stem + P["R_f"] + P["f_stub"], asc)], P["R_f"]))
  strokes.append(poly_stroke([(f_stem - P["f_bar_left"], XH - H), (f_stem + P["f_bar_right"], XH - H)], 0))
  f_right = max(f_stem + P["R_f"] + P["f_stub"], f_stem + P["f_bar_right"]) + H
  # r: stem + shoulder (quarter arc R_r) + stub, same construction as the f hook
  r_stem = f_right + P["gap_fr"] + H
  strokes.append(poly_stroke([(r_stem, H), (r_stem, XH - H), (r_stem + P["R_r"] + P["r_stub"], XH - H)], P["R_r"]))
  r_right = r_stem + P["R_r"] + P["r_stub"] + H
  # a: single-storey; ring of the waist radius + right stem
  a_c = r_right + P["gap_ra"] + RB + H
  rings.append((a_c, XM, RB))
  strokes.append(poly_stroke([(a_c + RB, H), (a_c + RB, XH - H)], 0))
  a_right = a_c + RB + H
  # c: open on the right with the mark's cut as its aperture (visible 55)
  c_c = a_right + P["gap_ac"] + RB + H
  half_chord = (M.CUT + W) / 2                            # cap centres 89 apart
  th = math.asin(half_chord / RB)
  strokes.append(arc_prims(c_c, XM, RB, th, 2*math.pi - th))
  c_right = c_c + RB * math.cos(th) + H
  return strokes, rings, c_right

DEFAULT = dict(asc=None, R_f=55, f_stub=21, f_bar_left=34, f_bar_right=55, R_r=55, r_stub=13,
               gap_fr=34, gap_ra=34, gap_ac=34, gap_mark=89)

def lockup(params=None):
  P = dict(DEFAULT); P.update(params or {})
  mprims = mark_contour_prims(); x0, y0, x1, y1 = bbox_of(mprims)
  mh = y1 - y0
  # centre the mark on the x-height: its ink spans XM -/+ mh/2 (typographic, y up)
  P["asc"] = XM + mh/2
  # place mark: its ink left at 0; screen y: typographic y_up -> -y
  dy = -(XM) - (y0 + y1)/2                                # mark centre -> typographic XM
  mp = tf(mprims, 1.0, -x0, dy)
  strokes, rings, right = letters((x1 - x0) + P["gap_mark"], P)
  return mp, strokes, rings, right, (0, -(XM + mh/2), right, -(XM - mh/2))

def fmt(p): return f"{p[0]:.3f} {p[1]:.3f}"

def path_d(mp, strokes, rings, sx=1.0, dx=0.0, dy=0.0):
  d = [M.outline(tf(mp, sx, dx, dy), W*sx)]
  for s in strokes: d.append(M.outline(tf(s, sx, dx, dy), W*sx))
  for (cx, cy, r) in rings:
    d.append(ring_d(cx*sx + dx, (cy*sx) - dy, r*sx, H*sx, fmt))
  return "".join(d)

LW, LH = 1215, 285                      # Omarchy's logo box; Logo.qml draws it at 810x190


def logo_path():
  """The lockup scaled to fill the logo box's height, centred across it."""
  mp, strokes, rings, right, bb = lockup()
  x0, y0, x1, y1 = bb
  s = LH / (y1 - y0)
  ox = (LW - (x1 - x0) * s) / 2
  return path_d(mp, strokes, rings, s, ox - x0 * s, -y0 * s)


def svg_logo(d):
  return ('<svg fill="none" height="285" viewBox="0 0 1215 285" width="1215" xmlns="http://www.w3.org/2000/svg">'
          '<title>frac</title><g fill="#000"><path fill-rule="nonzero" d="' + d + '"/></g></svg>\n')


if __name__ == "__main__":
  # An optional fill writes a coloured copy, as the README's light and dark lockups.
  d = logo_path()
  svg = svg_logo(d)
  if len(sys.argv) > 2: svg = svg.replace('fill="#000"', f'fill="{sys.argv[2]}"')
  open(sys.argv[1], "w").write(svg)
  print(d)
