// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: the 6WB maneuver arrows, drawn in perspective into plane 0x1F

namespace {

const double kPi = 3.14159265358979;
const double kHalf = 10;                             // half shaft width
struct V { double x, y; };
V norm(V a) { double l = sqrt(a.x * a.x + a.y * a.y); V r = { l > 0 ? a.x / l : 0, l > 0 ? a.y / l : 0 }; return r; }
bool g_hudArrow = false;                             // true while the HUD maneuver arrow is drawn
double g_hudScale = 0.8, g_hudOx = -14.0, g_hudOy = -23.0;   // HUD arrow fit; the hud-geom flag overrides it
const double kHudCx = 116.0, kHudCy = 120.0;
Pt P(double x, double y) {
    if (g_hudArrow) { x = kHudCx + (x - kHudCx) * g_hudScale + g_hudOx;
                      y = kHudCy + (y - kHudCy) * g_hudScale + g_hudOy; }
    Pt p; p.x = (int)floor(x + 0.5); p.y = (int)floor(y + 0.5); return p;
}
// path: centre line from the car to the base of the arrow head, which continues the last segment
void arrowOutline(const std::vector<V>& path, double half = kHalf, double headLen = 28, double headHalf = 25,
                  int type = 2) {
    const size_t n = path.size();
    if (n < 2) return;
    if (g_hudArrow) type = 3;                            // the HUD draws outlines in another colour: fill instead
    // at a joint the inner side meets in the miter point; a sharp turn bevels the outer side, because the miter
    // shoots far out (a 135 degree turn drew a big triangle)
    std::vector<V> sideA, sideB;                         // A = +normal side, B = -normal side
    for (size_t i = 0; i < n; ++i) {
        V d1 = i > 0 ? norm(V{path[i].x - path[i - 1].x, path[i].y - path[i - 1].y})
                     : norm(V{path[1].x - path[0].x, path[1].y - path[0].y});
        V d2 = i + 1 < n ? norm(V{path[i + 1].x - path[i].x, path[i + 1].y - path[i].y}) : d1;
        V n1 = { -d1.y, d1.x }, n2 = { -d2.y, d2.x };
        const double dot = d1.x * d2.x + d1.y * d2.y, cross = d1.x * d2.y - d1.y * d2.x;
        V m = norm(V{n1.x + n2.x, n1.y + n2.y});
        double c = m.x * n1.x + m.y * n1.y; if (c < 0.2) c = 0.2;
        const double k = half / c;
        V mA = { path[i].x + m.x * k, path[i].y + m.y * k }, mB = { path[i].x - m.x * k, path[i].y - m.y * k };
        if (i == 0 || i + 1 == n || dot > 0.5) { sideA.push_back(mA); sideB.push_back(mB); continue; }
        // sharp joint: cross > 0 bends towards +normal, so side B is the outer one
        V a1 = { path[i].x + n1.x * half, path[i].y + n1.y * half },
          a2 = { path[i].x + n2.x * half, path[i].y + n2.y * half };
        V b1 = { path[i].x - n1.x * half, path[i].y - n1.y * half },
          b2 = { path[i].x - n2.x * half, path[i].y - n2.y * half };
        if (cross > 0) { sideA.push_back(mA); sideB.push_back(b1); sideB.push_back(b2); }     // B is outer
        else { sideA.push_back(a1); sideA.push_back(a2); sideB.push_back(mB); }                // A is outer
    }
    V d = norm(V{path[n - 1].x - path[n - 2].x, path[n - 1].y - path[n - 2].y}), nn = { -d.y, d.x };
    V tip = { path[n - 1].x + d.x * headLen, path[n - 1].y + d.y * headLen };
    std::vector<Pt> o;
    for (size_t i = 0; i < sideA.size(); ++i) o.push_back(P(sideA[i].x, sideA[i].y));
    o.push_back(P(path[n - 1].x + nn.x * headHalf, path[n - 1].y + nn.y * headHalf));
    o.push_back(P(tip.x, tip.y));
    o.push_back(P(path[n - 1].x - nn.x * headHalf, path[n - 1].y - nn.y * headHalf));
    for (size_t i = sideB.size(); i-- > 0;) o.push_back(P(sideB[i].x, sideB[i].y));
    if (type == 2) o.push_back(o[0]);                    // closed outline (filled polygons close themselves)
    polyline(o, type);
}
// a line through points already placed by P(); the HUD shows no outlines in the fill colour, so there every segment
// becomes a filled band
void stroke(const std::vector<Pt>& pts, double half = 3) {
    if (!g_hudArrow) { polyline(pts, 2); return; }
    for (size_t i = 1; i < pts.size(); ++i) {
        const double ax = pts[i - 1].x, ay = pts[i - 1].y, bx = pts[i].x, by = pts[i].y;
        const double l = sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay));
        if (l <= 0) continue;
        const double nx = -(by - ay) / l * half, ny = (bx - ax) / l * half;
        const double xs[4] = { ax + nx, bx + nx, bx - nx, ax - nx }, ys[4] = { ay + ny, by + ny, by - ny, ay - ny };
        std::vector<Pt> q;
        for (int k = 0; k < 4; ++k) {
            Pt p; p.x = (int)floor(xs[k] + 0.5); p.y = (int)floor(ys[k] + 0.5); q.push_back(p);
        }
        polyline(q, 3);
    }
}
V at(V o, double angDeg, double len) {
    double a = angDeg * kPi / 180; V p = { o.x + sin(a) * len, o.y - cos(a) * len }; return p;
}
double g_dy = 0;                                     // big arrow moved up while a lane row is shown
const double kLift = 32;                             // everything raised
double Y(double y) { return y - g_dy - kLift; }
// the plane is drawn in perspective: vertical distances look about half as long as horizontal ones, so vertical
// components are stretched
const double kStretch = 1.5;
V atS(V o, double angDeg, double len) {
    double a = angDeg * kPi / 180; V p = { o.x + sin(a) * len, o.y - cos(a) * len * kStretch }; return p;
}
void turnArrow(double angDeg) {
    std::vector<V> p; p.push_back(V{116, Y(172)});
    if (angDeg == 0) { p.push_back(V{116, Y(78)}); arrowOutline(p); return; }
    // on the HUD a sharp turn's head went out under the plane: the knee higher, the arm without the stretch
    const bool sharp = g_hudArrow && fabs(angDeg) > 90; V knee = { 116, Y(sharp ? 100 : 128) };
    p.push_back(knee); p.push_back(sharp ? at(knee, angDeg, 46) : atS(knee, angDeg, 46));
    // on the HUD a right turn's head reached the plane's right edge and faded: the arrow a little to the left
    const double dx = g_hudArrow && angDeg > 0 ? -12 * sin(angDeg * kPi / 180) : 0;
    for (size_t i = 0; i < p.size(); ++i) p[i].x += dx;
    arrowOutline(p);
}
const double kRing = 31;                           // the roundabout's radius
int g_fill = 0, g_halo = -1;                         // the HUD arrow's colour, its outline's (hud-halo), -1 = none
// the HUD shows the plane flat: no perspective stretch there, or the ring comes out oval
V atR(V o, double angDeg, double len) { return g_hudArrow ? at(o, angDeg, len) : atS(o, angDeg, len); }
// a closed circle of radius r: a filled band of half width w on the HUD, else an outline; w = 0 fills the disc
void circle(V c, double r, double w) {
    std::vector<Pt> ring;
    if (g_hudArrow || w == 0) {
        for (int i = 0; i <= 36; ++i) { V p = atR(c, i * 10.0, r + w); ring.push_back(P(p.x, p.y)); }
        if (w > 0) for (int i = 36; i >= 0; --i) { V p = atR(c, i * 10.0, r - w); ring.push_back(P(p.x, p.y)); }
        polyline(ring, 3);
    } else {
        for (int i = 0; i <= 32; ++i) { V p = atR(c, i * 11.25, r); ring.push_back(P(p.x, p.y)); }
        polyline(ring, 2);
    }
}
// a thin ring, an island and one arrow from the entry along the ring to the exit (exitDeg: 0 = ahead, clockwise;
// dir -1 = counter-clockwise traffic); returns the centre, on the HUD a little down
bool g_rbUturn = false; double g_rbSweep = 0;   // the last roundabout: turned back, its sweep (the number's place)
V roundabout(double exitDeg, int dir, const std::string& others = "") {
    double sweep = dir < 0 ? 180.0 - exitDeg : exitDeg - 180.0;
    while (sweep <= 0) sweep += 360.0; while (sweep > 360.0) sweep -= 360.0;
    if (g_hudArrow && sweep < 35) { sweep = 35; exitDeg = 180.0 + dir * sweep; }   // its head left the plane below
    // turning back: entry right of the bottom, exit left of it, shorter, the ring higher; else the arrow overlaps
    // itself (the HUD cuts the overlap out) and its head points out of the plane
    g_rbUturn = sweep > 325.0; const double entryDeg = g_rbUturn ? 180.0 + dir * 25.0 : 180.0;
    g_rbSweep = sweep; if (g_rbUturn) { exitDeg = 180.0 - dir * 25.0; sweep = 310.0; }
    const V c = g_hudArrow ? V{112, Y(g_rbUturn ? 112 : 122)} : V{116, Y(116)};
    circle(c, kRing, 1.6);
    circle(c, 10, 0);
    // the roundabout's other exits (CarPlay, nav.state exits=): short stubs, so the arrow's exit can be counted
    for (size_t i = 0; i < others.size();) {
        const double d = 180.0 - atof(others.c_str() + i);
        V a = atR(c, d, kRing), b = atR(c, d, kRing + 9);
        std::vector<Pt> stub; stub.push_back(P(a.x, a.y)); stub.push_back(P(b.x, b.y)); stroke(stub, 1.6);
        const size_t e = others.find(',', i);
        if (e == std::string::npos) break;
        i = e + 1;
    }
    const V in = atR(c, entryDeg, kRing);
    std::vector<V> path; path.push_back(V{in.x, g_hudArrow ? c.y + kRing + 12 : Y(172)});
    for (double t = 0; t < sweep; t += 15) path.push_back(atR(c, entryDeg + dir * t, kRing));
    path.push_back(atR(c, exitDeg, kRing));
    path.push_back(atR(c, exitDeg, kRing + (g_rbUturn ? 9 : 14)));
    if (g_hudArrow && g_halo >= 0) {                 // the outline: a wider arrow in its colour, the arrow over it
        colour(kDraw, (uint8_t)g_halo); arrowOutline(path, 8, 19, 16); colour(kDraw, (uint8_t)g_fill);
    }
    arrowOutline(path, 5.5, 15, 12);
    return c;
}

}  // namespace
