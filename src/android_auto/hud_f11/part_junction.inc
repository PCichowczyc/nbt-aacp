// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: forks, ramps, merges and ferries as Google Maps shows them; the
// road to take is the thick arrow, a road not taken a thin line

namespace {

// a curve from the path's last point to b, bent towards c
void bendTo(std::vector<V>& p, V c, V b) {
    const V a = p[p.size() - 1];
    for (int i = 1; i <= 6; ++i) {
        const double t = i / 6.0, u = 1 - t;
        p.push_back(V{u * u * a.x + 2 * u * t * c.x + t * t * b.x, u * u * a.y + 2 * u * t * c.y + t * t * b.y});
    }
}
void thinRoad(const std::vector<V>& path) { arrowOutline(path, 3.2, 0, 3.2); }   // without a head
// s: 1 = right, -1 = left. A fork: both roads bend away, the thin one is the other
void forkArrow(int s) {
    const double x = 116 - s * 10;
    std::vector<V> other; other.push_back(V{x, Y(140)});
    bendTo(other, V{x, Y(116)}, V{x - s * 26, Y(92)}); other.push_back(V{x - s * 42, Y(77)});
    thinRoad(other);
    std::vector<V> p; p.push_back(V{x, Y(172)}); p.push_back(V{x, Y(140)});
    bendTo(p, V{x, Y(116)}, V{x + s * 26, Y(92)});
    arrowOutline(p);
}
// an exit, or a merge to one side: the road goes on straight, the arrow leaves it (Google has one sign for both)
void rampArrow(int s) {
    const double x = 116 - s * 16;
    std::vector<V> road; road.push_back(V{x, Y(144)}); road.push_back(V{x, Y(56)});
    thinRoad(road);
    std::vector<V> p; p.push_back(V{x, Y(172)}); p.push_back(V{x, Y(144)});
    bendTo(p, V{x, Y(114)}, V{x + s * 36, Y(100)});
    arrowOutline(p);
}
// into a roundabout, its exit unknown: a quarter of the ring; dir as in roundabout()
void roundEntry(int dir) {
    const V c = { 116.0 + dir * 8, Y(118) };
    circle(c, kRing, 1.6);
    std::vector<V> p; p.push_back(V{c.x, Y(172)});
    for (int t = 0; t <= 75; t += 15) p.push_back(atR(c, 180 + dir * t, kRing));
    p.push_back(V{c.x - dir * kRing, c.y - 8});
    arrowOutline(p, 6.5, 22, 17);
}
// out of a roundabout: the arrow leaves the ring, which goes on as a thin arc
void roundExit(int dir) {
    const V c = { 116.0 - dir * 34, Y(150) };
    std::vector<V> ring;
    for (int t = -10; t <= 60; t += 10) ring.push_back(atR(c, dir * t, 42));
    thinRoad(ring);
    std::vector<V> p; p.push_back(V{112.0 + dir * 24, Y(172)}); p.push_back(V{112.0 + dir * 24, Y(160)});
    bendTo(p, V{112.0 + dir * 24, Y(142)}, V{112.0 + dir * 10, Y(126)});
    bendTo(p, V{112, Y(112)}, V{112, Y(92)});
    arrowOutline(p);
}
// two roads become one, the side unknown: one shape with two legs; join = where the legs' middle lines meet
void mergeBoth(double cx, double base, double join, double neck, double half, double headLen, double headHalf,
               int type) {
    const double sn = 0.616, cs = 0.788, len = (base - join) / cs;     // the legs lean 38 degrees
    static const int sides[2] = { 1, -1 };
    std::vector<Pt> o; o.push_back(P(cx, neck - headLen));
    for (int k = 0; k < 2; ++k) {
        const int s = sides[k];
        std::vector<Pt> h; h.push_back(P(cx + s * headHalf, neck)); h.push_back(P(cx + s * half, neck));
        h.push_back(P(cx + s * half, join - half * (sn - (1 - cs) / sn * cs)));
        h.push_back(P(cx + s * (sn * len + half * cs), base - half * sn));
        h.push_back(P(cx + s * (sn * len - half * cs), base + half * sn));
        if (k == 0) h.push_back(P(cx, join + half / sn));
        for (size_t i = 0; i < h.size(); ++i) o.push_back(h[k == 0 ? i : h.size() - 1 - i]);
    }
    if (type == 2) o.push_back(o[0]);
    polyline(o, type);
}
void box(double x0, double y0, double x1, double y1) {
    std::vector<Pt> b; b.push_back(P(x0, y0)); b.push_back(P(x1, y0)); b.push_back(P(x1, y1)); b.push_back(P(x0, y1));
    polyline(b, 3);
}
void ferryBoat() {
    std::vector<Pt> hull; hull.push_back(P(74, Y(126))); hull.push_back(P(158, Y(126)));
    hull.push_back(P(144, Y(150))); hull.push_back(P(88, Y(150))); polyline(hull, 3);
    box(92, Y(108), 140, Y(121)); box(104, Y(92), 128, Y(103));
    std::vector<Pt> sea;
    for (int i = 0; i <= 6; ++i) sea.push_back(P(74 + i * 14, Y(i % 2 ? 158 : 164)));
    stroke(sea, 2);
}
void ferryTrain() {
    std::vector<Pt> body; body.push_back(P(90, Y(84))); body.push_back(P(142, Y(84)));
    body.push_back(P(142, Y(148))); body.push_back(P(90, Y(148))); body.push_back(P(90, Y(84))); stroke(body, 3);
    box(99, Y(94), 133, Y(114)); box(99, Y(128), 109, Y(138)); box(123, Y(128), 133, Y(138));
    std::vector<Pt> a; a.push_back(P(98, Y(152))); a.push_back(P(84, Y(168))); stroke(a, 2.5);
    std::vector<Pt> b; b.push_back(P(134, Y(152))); b.push_back(P(148, Y(168))); stroke(b, 2.5);
}
// ramps onto a road that are plain turns, as the turn they look like (types: see drawManeuver)
int plainTurn(int type) { return type >= 13 && type <= 20 ? type - 8 : type; }

}  // namespace
