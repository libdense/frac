# frac mark: exact construction (lines + circular arcs, no flattening).
#
# Mathematics
#   * Order-1 3D Hilbert generator = the 3-bit reflected Gray code
#     000 001 011 010 110 111 101 100 (Skilling 2004 builds every order from it).
#   * Its ends differ in one bit, so joining them closes a Hamiltonian cycle of the
#     cube Q3: the seam that splits the cube's surface into two congruent
#     three-face halves (inside and outside of the drawn loop).
#   * The seam has a rotary-reflection (S4) axis. Seen in Schlegel perspective
#     down that axis from an eye sqrt(5) half-edges from the centre, the far face is
#     drawn at (sqrt5-1)/(sqrt5+1) = 1/phi^2 of the near face. The seam is planar
#     there (no crossings; every parallel projection of it crosses itself).
#   * Opening the seam at its true Hilbert closing edge (a near-face edge, the rim)
#     gives the generator back: that gap is the fixed boundary cut.
# Metrics (Fibonacci): stroke 34; waist fillets 21 inside / 55 outside (centreline 38);
#   round joins at the acute rim corners; visible cut 55; ink width 377 on the 512
#   Colony canvas.
import math, sys

PHI = (1 + 5 ** 0.5) / 2
GRAY = [(0,0,0),(0,0,1),(0,1,1),(0,1,0),(1,1,0),(1,1,1),(1,0,1),(1,0,0)]
W, R_IN, R_OUT, CUT, SPAN, SIZE = 34, 21, 55, 55, 377, 512
R_C = R_IN + W / 2                                   # 38 = centreline fillet radius
assert R_IN + W == R_OUT                             # 21 + 34 = 55

def seam_points():
  eye = 5 ** 0.5                                     # eye distance in half-edges
  r = (eye - 1) / (eye + 1)                          # far/near Schlegel ratio
  assert abs(r - 1 / PHI ** 2) < 1e-12
  half = (SPAN - W) / 2                              # rim bars at the extremes -> ink width == SPAN
  c = SIZE / 2
  pts = []
  for p in GRAY:
    q = (p[0], p[1], 1 - p[2])                       # the Gray start face is the near face
    s = 1.0 if q[2] == 1 else r
    u, v = (2*q[0] - 1) * s, (2*q[1] - 1) * s
    pts.append((c - v * half, c + u * half))       # quarter turn: cut on the right rim bar
  g = (CUT + W) / 2                                  # cap centres sit CUT + W apart (89)
  a, b = pts[-1], pts[0]                             # the cut edge 100 -> 000 on the rim
  L = math.dist(a, b); ux, uy = (b[0]-a[0]) / L, (b[1]-a[1]) / L
  mx, my = (a[0]+b[0]) / 2, (a[1]+b[1]) / 2
  return [(mx + ux*g, my + uy*g)] + pts + [(mx - ux*g, my - uy*g)]

R_RIM = W / 2                                        # 17: round join (inside 0, outside 34)

def corners(pts, R):
  """Fillet each interior vertex: R at waist corners, a round join at acute rim corners."""
  n = len(pts); tl = [0.0] * n; geo = [None] * n
  for i in range(1, n-1):
    p0, p1, p2 = pts[i-1], pts[i], pts[i+1]
    u = ((p0[0]-p1[0]) / math.dist(p0, p1), (p0[1]-p1[1]) / math.dist(p0, p1))
    v = ((p2[0]-p1[0]) / math.dist(p2, p1), (p2[1]-p1[1]) / math.dist(p2, p1))
    ang = math.acos(max(-1.0, min(1.0, u[0]*v[0] + u[1]*v[1])))
    Ri = R_RIM if ang < math.radians(89) else R
    tl[i] = Ri / math.tan(ang / 2); geo[i] = (u, v, ang, Ri)
  for i in range(n-1):
    assert tl[i] + tl[i+1] <= math.dist(pts[i], pts[i+1]) + 1e-9, f"edge {i} too short for fillets"
  prims = []; cur = pts[0]
  for i in range(1, n-1):
    p1 = pts[i]; u, v, ang, R = geo[i]; t = tl[i]
    a = (p1[0] + u[0]*t, p1[1] + u[1]*t); b = (p1[0] + v[0]*t, p1[1] + v[1]*t)
    bis = (u[0] + v[0], u[1] + v[1]); bl = math.hypot(*bis); bis = (bis[0]/bl, bis[1]/bl)
    k = R / math.sin(ang / 2); ctr = (p1[0] + bis[0]*k, p1[1] + bis[1]*k)
    din = (-u[0], -u[1])
    sweep = 1 if din[0]*(ctr[1]-a[1]) - din[1]*(ctr[0]-a[0]) > 0 else 0
    prims.append(('L', cur, a)); prims.append(('A', ctr, R, a, b, sweep)); cur = b
  prims.append(('L', cur, pts[-1]))
  return prims

def tangent(prim, end):
  if prim[0] == 'L':
    d = (prim[2][0]-prim[1][0], prim[2][1]-prim[1][1]); L = math.hypot(*d); return (d[0]/L, d[1]/L)
  ctr, R, a, b, sw = prim[1:]; p = b if end else a
  rx, ry = (p[0]-ctr[0]) / R, (p[1]-ctr[1]) / R
  return (-ry, rx) if sw == 1 else (ry, -rx)

def offset(prim, h):
  def sh(p, d): return (p[0] + d[1]*h, p[1] - d[0]*h)            # left normal on a y-down screen
  if prim[0] == 'L':
    d = tangent(prim, False); return ('L', sh(prim[1], d), sh(prim[2], d))
  ctr, R, a, b, sw = prim[1:]
  qa, qb = sh(a, tangent(prim, False)), sh(b, tangent(prim, True))
  return ('A', ctr, math.dist(qa, ctr), qa, qb, sw)

def reverse(prim):
  if prim[0] == 'L': return ('L', prim[2], prim[1])
  ctr, R, a, b, sw = prim[1:]; return ('A', ctr, R, b, a, 1 - sw)

def start(prim): return prim[1] if prim[0] == 'L' else prim[3]
def f(p): return f"{p[0]:.3f} {p[1]:.3f}".replace(".000", "")

def outline(prims, w):
  h = w / 2
  left = [offset(p, h) for p in prims]
  right = [reverse(offset(p, -h)) for p in reversed(prims)]
  d = [f"M{f(start(left[0]))}"]
  def emit(seq):
    for p in seq:
      if p[0] == 'L': d.append(f"L{f(p[2])}")
      else: d.append(f"A{p[2]:.3f} {p[2]:.3f} 0 0 {p[5]} {f(p[4])}")
  emit(left); d.append(f"A{h:g} {h:g} 0 0 1 {f(start(right[0]))}")
  emit(right); d.append(f"A{h:g} {h:g} 0 0 1 {f(start(left[0]))}Z")
  return "".join(d)

def ink_bbox(prims, w):
  h = w / 2; xs = []; ys = []
  for p in prims:
    if p[0] == 'L':
      for q in (p[1], p[2]): xs += [q[0]-h, q[0]+h]; ys += [q[1]-h, q[1]+h]
    else:
      ctr, R, a, b, sw = p[1:]
      a0 = math.atan2(a[1]-ctr[1], a[0]-ctr[0]); a1 = math.atan2(b[1]-ctr[1], b[0]-ctr[0]); da = a1 - a0
      if sw == 1 and da < 0: da += 2*math.pi
      if sw == 0 and da > 0: da -= 2*math.pi
      for k in range(721):
        t = a0 + da*k/720
        for rr in (R - h, R + h): xs.append(ctr[0] + rr*math.cos(t)); ys.append(ctr[1] + rr*math.sin(t))
  return min(xs), min(ys), max(xs), max(ys)

TITLE = "frac"
DESC = ("Order-1 three-dimensional Hilbert generator (the 3-bit reflected Gray code) closed into the seam "
        "of the cavity cube, which divides its surface into two congruent three-face halves; seen in Schlegel "
        "perspective down the seam's rotary-reflection axis from √5 half-edges, so the far face is 1/φ² "
        "of the near; one rim edge opened as the fixed boundary cut. Stroke 34, waist fillets 21 and 55, round rim joins, cut 55, width 377.")

def svg(d, fill):
  return ('<svg xmlns="http://www.w3.org/2000/svg" xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape" '
          'width="512" height="512" viewBox="0 0 512 512">'
          f'<title>{TITLE}</title><desc>{DESC}</desc>'
          '<g inkscape:groupmode="layer" inkscape:label="geometry" id="geometry">'
          f'<path id="mark" fill="{fill}" fill-rule="evenodd" d="{d}"/></g></svg>\n')

if __name__ == "__main__":
  pts = seam_points(); prims = corners(pts, R_C)
  d = outline(prims, W)
  bb = ink_bbox(prims, W)
  print("ink bbox", [round(v, 2) for v in bb], "w", round(bb[2]-bb[0], 2), "h", round(bb[3]-bb[1], 2), file=sys.stderr)
  print("vertices", [(round(x, 3), round(y, 3)) for x, y in pts], file=sys.stderr)
  out = sys.argv[1] if len(sys.argv) > 1 else "."
  open(f"{out}/frac-mark.svg", "w").write(svg(d, "#000000"))
  open(f"{out}/frac-mark-dark.svg", "w").write(svg(d, "#ffffff"))
