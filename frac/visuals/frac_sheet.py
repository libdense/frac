# frac construction sheet: the mark drawn as a 1960s drafting sheet, from the
# same exact geometry as frac_mark.py (no hand-placed coordinates).
#
#   python3 frac_sheet.py out.svg
#
# The SVG names Noto Sans Mono, the one font the boot image carries; render it
# at 3840x2400 with that font installed (themes/frac/backgrounds/ holds the
# render). Vellum, carbon ink and pencil; vermilion only for the one redline,
# the fixed boundary cut.
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import frac_mark as M

W, H = 3840, 2400
VELLUM, INK, PENCIL, HATCH, GRID, RED = "#F6F4EE", "#0B0B0C", "#8C8A85", "#B9B6AE", "#DCD9D1", "#D13B27"
FONT = "Noto Sans Mono"
K = 3.0                                    # px per mark unit
CX, CY = 1403, 1200                        # mark centre (256, 256) on the sheet
OUT, IN = 150, 186                         # sheet border insets


def px(p):
  return (CX + (p[0] - 256) * K, CY + (p[1] - 256) * K)


def tf(prims):
  out = []
  for q in prims:
    if q[0] == 'L': out.append(('L', px(q[1]), px(q[2])))
    else: out.append(('A', px(q[1]), q[2] * K, px(q[3]), px(q[4]), q[5]))
  return out


def arc_points(ctr, r, a, b, sweep, step=math.radians(2)):
  a0 = math.atan2(a[1] - ctr[1], a[0] - ctr[0]); a1 = math.atan2(b[1] - ctr[1], b[0] - ctr[0]); da = a1 - a0
  if sweep == 1 and da < 0: da += 2 * math.pi
  if sweep == 0 and da > 0: da -= 2 * math.pi
  n = max(2, int(abs(da) / step))
  return [(ctr[0] + r * math.cos(a0 + da * i / n), ctr[1] + r * math.sin(a0 + da * i / n)) for i in range(n + 1)]


def contour(prims, w):
  """The stroke's outline as one closed polygon: left side, end cap, right side, start cap."""
  h = w / 2
  left = [M.offset(p, h) for p in prims]
  right = [M.reverse(M.offset(p, -h)) for p in reversed(prims)]
  pts = []
  def walk(seq):
    for p in seq:
      pts.extend([p[1], p[2]] if p[0] == 'L' else arc_points(p[1], p[2], p[3], p[4], p[5]))
  walk(left)
  pts.extend(arc_points(prims[-1][2] if prims[-1][0] == 'L' else prims[-1][4], h, pts[-1], M.start(right[0]), 1))
  walk(right)
  pts.extend(arc_points(prims[0][1] if prims[0][0] == 'L' else prims[0][3], h, pts[-1], M.start(left[0]), 1))
  return pts


def hatch(poly, pitch=15):
  """45-degree section lines clipped to a polygon (even-odd)."""
  segs = []
  ks = [x + y for x, y in poly]
  c = math.floor(min(ks) / pitch) * pitch
  while c < max(ks):
    hits = []
    for (x0, y0), (x1, y1) in zip(poly, poly[1:] + poly[:1]):
      s0, s1 = x0 + y0 - c, x1 + y1 - c
      if (s0 < 0) != (s1 < 0):
        t = s0 / (s0 - s1); hits.append(x0 + (x1 - x0) * t)
    hits.sort()
    for xa, xb in zip(hits[0::2], hits[1::2]):
      segs.append(((xa, c - xa), (xb, c - xb)))
    c += pitch
  return segs


class Sheet:
  def __init__(self):
    self.e = []

  def add(self, s):
    self.e.append(s)

  def line(self, a, b, color=INK, w=2.0, dash=None, cap="butt"):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    self.add(f'<line x1="{a[0]:.2f}" y1="{a[1]:.2f}" x2="{b[0]:.2f}" y2="{b[1]:.2f}" stroke="{color}" stroke-width="{w}" stroke-linecap="{cap}"{d}/>')

  def text(self, p, s, size=26, color=INK, anchor="start"):
    s = s.replace("&", "&amp;").replace("<", "&lt;")
    self.add(f'<text x="{p[0]:.1f}" y="{p[1]:.1f}" font-family="{FONT}" font-size="{size}" fill="{color}" text-anchor="{anchor}">{s}</text>')

  def arrow(self, tip, toward, color=INK, size=22):
    ux, uy = toward[0] - tip[0], toward[1] - tip[1]; L = math.hypot(ux, uy); ux, uy = ux / L, uy / L
    b = (tip[0] + ux * size, tip[1] + uy * size); n = (-uy * size * 0.28, ux * size * 0.28)
    self.add(f'<path d="M{tip[0]:.2f} {tip[1]:.2f}L{b[0] + n[0]:.2f} {b[1] + n[1]:.2f}L{b[0] - n[0]:.2f} {b[1] - n[1]:.2f}Z" fill="{color}"/>')

  def dimension(self, a, b, offset, label, color=INK, size=30):
    """A linear dimension between a and b, its line `offset` px off to the left of a->b."""
    ux, uy = b[0] - a[0], b[1] - a[1]; L = math.hypot(ux, uy); ux, uy = ux / L, uy / L
    nx, ny = uy, -ux
    da = (a[0] + nx * offset, a[1] + ny * offset); db = (b[0] + nx * offset, b[1] + ny * offset)
    g = 12 if offset > 0 else -12
    self.line((a[0] + nx * g, a[1] + ny * g), (da[0] + nx * g * 1.6, da[1] + ny * g * 1.6), color, 1.6)
    self.line((b[0] + nx * g, b[1] + ny * g), (db[0] + nx * g * 1.6, db[1] + ny * g * 1.6), color, 1.6)
    self.line(da, db, color, 1.6)
    self.arrow(da, db, color); self.arrow(db, da, color)
    m = ((da[0] + db[0]) / 2 + nx * 18, (da[1] + db[1]) / 2 + ny * 18)
    if abs(ux) > abs(uy):
      self.text((m[0], m[1] + (0 if ny < 0 else size * 0.7)), label, size, color, "middle")
    else:
      self.add(f'<text x="0" y="0" font-family="{FONT}" font-size="{size}" fill="{color}" text-anchor="middle" '
               f'transform="translate({m[0] + (0 if nx < 0 else size * 0.7):.1f} {m[1]:.1f}) rotate(-90)">{label}</text>')

  def svg(self):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">'
            f'<title>frac: mark construction</title><rect width="{W}" height="{H}" fill="{VELLUM}"/>' + "".join(self.e) + "</svg>\n")


def wrap(s, n):
  out, cur = [], ""
  for word in s.split():
    if len(cur) + len(word) + (1 if cur else 0) > n: out.append(cur); cur = word
    else: cur = (cur + " " + word) if cur else word
  return out + ([cur] if cur else [])


def build(lockup_d=None):
  S = Sheet()
  # Sheet border and zones
  S.add(f'<rect x="{OUT}" y="{OUT}" width="{W - 2 * OUT}" height="{H - 2 * OUT}" fill="none" stroke="{INK}" stroke-width="5"/>')
  S.add(f'<rect x="{IN}" y="{IN}" width="{W - 2 * IN}" height="{H - 2 * IN}" fill="none" stroke="{INK}" stroke-width="2"/>')
  zw, zh = (W - 2 * OUT) / 8, (H - 2 * OUT) / 5
  for i in range(8):
    x = OUT + zw * i
    if i: S.line((x, OUT), (x, IN), INK, 2); S.line((x, H - IN), (x, H - OUT), INK, 2)
    for y in (OUT + 27, H - OUT - 9): S.text((x + zw / 2, y), str(i + 1), 22, INK, "middle")
  for j in range(5):
    y = OUT + zh * j
    if j: S.line((OUT, y), (IN, y), INK, 2); S.line((W - IN, y), (W - OUT, y), INK, 2)
    for x in (OUT + 18, W - OUT - 18): S.text((x, y + zh / 2 + 8), "ABCDE"[j], 22, INK, "middle")
  # Grid: a cross every stroke width (34 units), registered on the mark's centre
  p = 34 * K
  gx = CX - math.floor((CX - IN - 40) / p) * p
  while gx < W - IN - 40:
    gy = CY - math.floor((CY - IN - 40) / p) * p
    while gy < H - IN - 40:
      S.line((gx - 6, gy), (gx + 6, gy), GRID, 1.6); S.line((gx, gy - 6), (gx, gy + 6), GRID, 1.6)
      gy += p
    gx += p
  # The cube in Schlegel view: every edge in pencil; the seam's edges as chain centrelines; the cut as a phantom
  pts = M.seam_points(); verts = {}
  for code in M.GRAY:
    q = (code[0], code[1], 1 - code[2]); s = 1.0 if q[2] == 1 else (5 ** 0.5 - 1) / (5 ** 0.5 + 1)
    u, v = (2 * q[0] - 1) * s, (2 * q[1] - 1) * s; half = (M.SPAN - M.W) / 2
    verts[code] = (256 - v * half, 256 + u * half)
  seam = list(zip(M.GRAY, M.GRAY[1:]))
  for a in M.GRAY:
    for b in M.GRAY:
      if a < b and sum(x != y for x, y in zip(a, b)) == 1:
        if (a, b) in seam or (b, a) in seam: S.line(px(verts[a]), px(verts[b]), PENCIL, 1.6, "48 10 6 10")
        elif {a, b} == {M.GRAY[0], M.GRAY[-1]}: S.line(px(verts[a]), px(verts[b]), PENCIL, 1.6, "26 12 6 12 6 12")
        else: S.line(px(verts[a]), px(verts[b]), PENCIL, 1.6)
  # The stroke: section-hatched, outlined in ink
  prims = M.corners(pts, M.R_C); poly = contour(tf(prims), M.W * K)
  for a, b in hatch(poly): S.line(a, b, HATCH, 1.6)
  S.add(f'<path d="{M.outline(tf(prims), M.W * K)}" fill="none" stroke="{INK}" stroke-width="3.2" stroke-linejoin="round"/>')
  # Vertices: the Gray code at each, set outward from the centre
  for code, v in verts.items():
    P = px(v); dx, dy = v[0] - 256, v[1] - 256; L = math.hypot(dx, dy)
    S.add(f'<circle cx="{P[0]:.2f}" cy="{P[1]:.2f}" r="7" fill="{VELLUM}" stroke="{PENCIL}" stroke-width="1.6"/>')
    label = "".join(map(str, code))
    if abs(dx) > 100:
      S.text((P[0] + dx / L * 130, P[1] + dy / L * 130 + 9), label, 26, PENCIL, "middle")
    else:
      # Inside the far face, clear of the waist bar the vertex sits on.
      S.text((P[0] - math.copysign(50, dx), P[1] - math.copysign(91, dy) + (0 if dy > 0 else 18)), label, 26, PENCIL, "middle")
  # Overall dimensions, from the ink box
  x0, y0, x1, y1 = M.ink_bbox(prims, M.W)
  S.dimension(px((x0, y0)), px((x1, y0)), 150, "377")
  S.dimension(px((x0, y1)), px((x0, y0)), 150, f"{y1 - y0:.2f}")
  # Stroke width across the left rim bar, at the mark's centre line
  bar = verts[M.GRAY[3]][0]
  a, b = px((bar - M.W / 2, 256 + 40)), px((bar + M.W / 2, 256 + 40))
  S.dimension(a, b, -1, "", INK, 26)
  S.text((b[0] + 16, b[1] + 9), "34", 26)
  # The cut: the one redline
  rim = pts[0][0]; g0, g1 = pts[0][1] + M.W / 2, pts[-1][1] - M.W / 2
  S.dimension(px((rim + M.W / 2, g1)), px((rim + M.W / 2, g0)), -170, "55", RED, 30)
  tx, ty = px((rim + M.W / 2, 256))[0] + 230, px((0, 256))[1]
  S.text((tx, ty - 8), "FIXED BOUNDARY CUT", 26, RED)
  S.text((tx, ty + 30), "the closing edge 100–000, opened", 22, RED)
  # Waist fillets, on the upper right waist corner
  v = verts[M.GRAY[1]]; a = M.GRAY[0]; b = M.GRAY[2]
  ux, uy = verts[a][0] - v[0], verts[a][1] - v[1]; L = math.hypot(ux, uy); ux, uy = ux / L, uy / L
  wx, wy = verts[b][0] - v[0], verts[b][1] - v[1]; L = math.hypot(wx, wy); wx, wy = wx / L, wy / L
  bx, by = ux + wx, uy + wy; L = math.hypot(bx, by); bx, by = bx / L, by / L
  ang = math.acos(ux * wx + uy * wy); ctr = (v[0] + bx * M.R_C / math.sin(ang / 2), v[1] + by * M.R_C / math.sin(ang / 2))
  outer = px((ctr[0] - bx * M.R_OUT, ctr[1] - by * M.R_OUT)); inner = px((ctr[0] - bx * M.R_IN, ctr[1] - by * M.R_IN))
  end = (outer[0] - bx * 150, outer[1] - by * 150)
  S.line(outer, end, INK, 1.6); S.arrow(outer, end); S.line(end, (end[0] + 60, end[1]), INK, 1.6)
  S.text((end[0] + 70, end[1] + 10), "R55", 28)
  c = px(ctr); S.line(c, inner, INK, 1.6); S.arrow(inner, c)
  S.add(f'<circle cx="{c[0]:.2f}" cy="{c[1]:.2f}" r="4" fill="{INK}"/>')
  S.line(c, (c[0] - 70, c[1]), INK, 1.6); S.text((c[0] - 80, c[1] + 10), "R21", 28, INK, "end")
  # The ratio, in the far face it sets
  for i, (s, col, size) in enumerate([("far : near", PENCIL, 24), ("1 : φ²", INK, 34), ("eye at √5", PENCIL, 24)]):
    S.text((CX, CY - 46 + i * 46), s, size, col, "middle")
  # Notes
  nx, ny = 2700, 330
  S.text((nx, ny), "NOTES", 26, INK); ny += 60
  notes = [
    "Seam: the order-1 three-dimensional Hilbert generator, the 3-bit reflected Gray code 000 001 011 010 110 111 101 100. Its ends differ in one bit, so it closes into a Hamiltonian cycle of the cube that splits the surface into two congruent three-face halves.",
    "View: Schlegel perspective down the seam's rotary-reflection axis, eye √5 half-edges out, so the far face draws at (√5 − 1)/(√5 + 1) = 1/φ² of the near. Every parallel projection of the seam crosses itself.",
    "Cut: the Hilbert closing edge 100–000 on the near face, opened. Visible gap 55; cap centres 89 apart.",
    "Stroke 34. Waist fillets R21 inside, R55 outside. Rim joins round.",
    "Units: the 512 Colony canvas. Chain lines are centrelines; the phantom line is the cut edge.",
  ]
  for i, note in enumerate(notes):
    lines = wrap(note, 52)
    S.text((nx, ny), f"{i + 1}.", 24, PENCIL)
    for line in lines:
      S.text((nx + 52, ny), line, 24, INK); ny += 38
    ny += 22
  # Title block
  tx0, ty0, tx1, ty1 = 2600, 1700, W - IN, H - IN
  S.add(f'<rect x="{tx0}" y="{ty0}" width="{tx1 - tx0}" height="{ty1 - ty0}" fill="{VELLUM}" stroke="{INK}" stroke-width="3"/>')
  rows = [ty0, ty0 + 200, ty0 + 290, ty0 + 380, ty1]
  for y in rows[1:-1]: S.line((tx0, y), (tx1, y), INK, 1.6)
  if lockup_d:
    sc = 104 / 285
    S.add(f'<g transform="translate({tx0 + 36 - 119.41 * sc:.2f} {ty0 + 48:.2f}) scale({sc:.5f})"><path d="{lockup_d}" fill="{INK}"/></g>')
  S.text((tx0 + 560, ty0 + 92), "MARK CONSTRUCTION", 34, INK)
  S.text((tx0 + 560, ty0 + 140), "the seam of the cavity cube", 24, PENCIL)
  def cell(x, y, label, value, size=28):
    S.text((x + 20, y + 30), label, 18, PENCIL); S.text((x + 20, y + 72), value, size, INK)
  cell(tx0, rows[1], "VIEW", "Schlegel, down the S4 axis, eye at √5 half-edges")
  cell(tx0, rows[2], "BOOT", "I KHET.NU  ·  II MAAT.REN  ·  III IB.KA")
  third = (tx1 - tx0) / 3
  for i, (lab, val) in enumerate([("UNITS", "512 canvas"), ("STROKE", "34"), ("SHEET", "1 / 1")]):
    if i: S.line((tx0 + third * i, rows[3]), (tx0 + third * i, ty1), INK, 1.6)
    cell(tx0 + third * i, rows[3], lab, val)
  return S.svg()


if __name__ == "__main__":
  root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
  logo = open(os.path.join(root, "logo.svg")).read()
  d = logo.split(' d="', 1)[1].split('"', 1)[0]
  open(sys.argv[1], "w").write(build(d))
