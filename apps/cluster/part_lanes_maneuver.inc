// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: the lane row and the 6WB maneuver drawing

namespace {

struct Lane { std::vector<int> other; int take; };        // its directions not to take, the one to take or -1
// a shape digit, then h for the direction to take; '/' between a lane's directions: "1o/5h,1o"
std::vector<Lane> parseLanes(const std::string& s) {
    std::vector<Lane> v;
    size_t i = 0;
    while (i < s.size()) {
        size_t e = s.find(',', i); if (e == std::string::npos) e = s.size();
        Lane l; l.take = -1;
        for (size_t k = i; k + 1 < e; k += 3) {
            const int shape = s[k] >= '0' && s[k] <= '9' ? s[k] - '0' : 1;
            if (s[k + 1] == 'h') l.take = shape; else l.other.push_back(shape);
        }
        if (e > i) v.push_back(l);
        i = e + 1;
    }
    return v;
}
// one direction in the lane strip 0x23: filled = to take, else an outline (grey was invisible)
// shared: the lane has more directions: lower knee, smaller heads; branch: without the shaft
void smallArrow(double cx, int shape, bool take, bool shared, bool branch) {
    static const double ang[10] = { 0, 0, -45, 45, -90, 90, -135, 135, 0, 0 };
    const double base = 35, angDeg = ang[shape], bend = fabs(angDeg);
    const double knee = !shared ? 21 : bend == 45 ? 28 : bend > 90 ? 18 : 24;
    const double top = !shared ? 14 : shape >= 8 ? 7 : 12;
    std::vector<V> p; if (!branch) p.push_back(V{cx, base});
    if (shape >= 8) {
        const double s = shape == 8 ? -1 : 1;
        p.push_back(V{cx + (branch ? s * 3 : 0), top}); p.push_back(V{cx + s * 10, top});
        p.push_back(V{cx + s * 10, top + (shared ? 3 : 6)});
    } else if (angDeg == 0) { if (branch) p.push_back(V{cx, knee - 5}); p.push_back(V{cx, top}); }
    else {
        V k = { cx, knee }; p.push_back(branch ? at(k, angDeg, 4) : k);
        p.push_back(at(k, angDeg, !shared ? 7 : bend == 45 ? 11 : 8));
    }
    arrowOutline(p, 3, shared ? 7 : 8, shared ? 6 : 7, take ? 3 : 2);
}
// one lane: what it also allows as outlines, the direction to take filled over them
void laneArrow(double cx, const Lane& l) {
    const bool shared = l.other.size() + (l.take >= 0 ? 1 : 0) > 1;
    for (size_t i = 0; i < l.other.size(); ++i) smallArrow(cx, l.other[i], false, shared, l.take >= 0 || i > 0);
    if (l.take >= 0) smallArrow(cx, l.take, true, shared, false);
}
void drawLanes(const std::vector<Lane>& lanes) {
    // the HUD's strip is 208 wide (the cluster's 283): centred in it, the last lane never past x 190, the step smaller
    // when they don't fit (also in the cluster while the HUD gets them)
    const double n = (double)(lanes.size() < 9 ? lanes.size() : 9), right = g_toHud ? 190 : 265;
    const double step = n > 1 && (right - 18) / (n - 1) < 30 ? (right - 18) / (n - 1) : 30;
    double x0 = (g_toHud ? 104 : 141) - step * (n - 1) / 2.0;
    if (x0 + step * (n - 1) > right) x0 = right - step * (n - 1);
    g_inst = kLanes; g_item = 0x80;
    clearInst(kLanes); colour(kLanes, kColour); lineWidth(kLanes, kLaneLine);
    for (size_t i = 0; i < lanes.size() && i < 9; ++i) laneArrow(x0 + i * step, lanes[i]);
    g_inst = kDraw;
}
// the finish: a short pole and a chequered flag, three squares by two; side 1 / -1: right / left of the road
void destination(int side) {
    const double x0 = 106 + side * 24, y0 = Y(92), q = 12, qy = 12 * 0.75 * kStretch;
    std::vector<Pt> pole; pole.push_back(P(x0 - 2, Y(150))); pole.push_back(P(x0 - 2, y0 - 2)); stroke(pole, 1.8);
    if (side) {
        std::vector<V> road; road.push_back(V{116.0 - side * 24, Y(172)}); road.push_back(V{116.0 - side * 24, Y(96)});
        arrowOutline(road, 6, 20, 16);
    }
    for (int r = 0; r < 2; ++r)
        for (int k = 0; k < 3; ++k) {
            if ((r + k) % 2) continue;
            std::vector<Pt> sq;
            sq.push_back(P(x0 + k * q, y0 + r * qy)); sq.push_back(P(x0 + (k + 1) * q, y0 + r * qy));
            sq.push_back(P(x0 + (k + 1) * q, y0 + (r + 1) * qy)); sq.push_back(P(x0 + k * q, y0 + (r + 1) * qy));
            polyline(sq, 3);
        }
    std::vector<Pt> frame; frame.push_back(P(x0, y0)); frame.push_back(P(x0 + 3 * q, y0));
    frame.push_back(P(x0 + 3 * q, y0 + 2 * qy)); frame.push_back(P(x0, y0 + 2 * qy)); stroke(frame, 0.8);
}
const double* strokes(char c, int& n);               // the DIN road-sign figures (part_picture.inc)
// the exit number at the roundabout's lower left, where the arrow (counter-clockwise from the bottom) passes only on
// a U-turn, in the road-sign figures (a 1 with its flag)
void exitDigit(V c, int d) {
    if (d < 1 || d > 9) return;
    int n = 0; const double* p = strokes((char)('0' + d), n);
    if (!p) return;
    const double sc = 3.2, w = 4 * sc, h = 8 * sc * (g_hudArrow ? 1.0 : kStretch * 0.75);
    // below a left exit's head; turning back level with the centre; an exit at the lower left puts it above;
    // further out where the arrow comes near the ring's left side
    const double s = g_rbSweep, gap = g_rbUturn ? 18 : (s > 200 && s < 260) || s > 280 ? 14 : 10;
    const double x0 = c.x - kRing - gap - w;
    const double y0 = g_rbUturn ? c.y - h / 2 : s > 280 ? c.y - h - 14 : s >= 260 ? c.y + 19 : c.y + 17;
    if (!g_hudArrow) lineWidth(kDraw, 2);
    for (int i = 0; i + 1 < n; ++i) {
        if (p[2 * i] < 0 || p[2 * i + 2] < 0) continue;
        std::vector<Pt> l; l.push_back(P(x0 + p[2 * i] * sc, y0 + p[2 * i + 1] * h / 8));
        l.push_back(P(x0 + p[2 * i + 2] * sc, y0 + p[2 * i + 3] * h / 8));
        stroke(l, 1.4);
    }
    if (!g_hudArrow) lineWidth(kDraw, kLine);
}
void uTurn(bool left) {
    int s = left ? -1 : 1;
    std::vector<V> p; p.push_back(V{116.0 - s * 22, Y(172)}); p.push_back(V{116.0 - s * 22, Y(96)});
    p.push_back(V{116.0 + s * 22, Y(96)}); p.push_back(V{116.0 + s * 22, Y(132)});
    arrowOutline(p);
}
void drawManeuver(int type, bool hasAngle, long long angle, const std::string& exits = "", int exitNo = 0) {
    switch (plainTurn(type)) {
        case 3: case 25: forkArrow(-1); break;               // keep left, fork left
        case 4: case 26: forkArrow(1); break;                // keep right, fork right
        case 5: turnArrow(-45); break;                       // slight left
        case 6: turnArrow(45); break;                        // slight right
        case 7: turnArrow(-90); break;                       // turn left
        case 8: turnArrow(90); break;                        // turn right
        case 9: turnArrow(-135); break;                      // sharp left
        case 10: turnArrow(135); break;                      // sharp right
        case 11: uTurn(true); break;
        case 12: uTurn(false); break;
        case 21: case 23: rampArrow(-1, type == 23); break;  // exit left
        case 22: case 24: rampArrow(1, type == 24); break;   // exit right
        case 27: mergeArrow(-1); break;
        case 28: mergeArrow(1); break;
        case 29: mergeBoth(116, Y(164), Y(112), Y(78), kHalf, 28, 25, g_hudArrow ? 3 : 2); break;   // side unknown
        case 37: case 47: case 48: ferryBoat(); break;
        case 38: case 49: case 50: ferryTrain(); break;
        case 30: case 31: case 32: case 33: case 34: case 35: case 43: case 44: case 45: case 46: {
            // counter-clockwise (right-hand traffic) roundabouts: exit angle counted counter-clockwise from the entry
            double exitDeg = hasAngle ? 180.0 - (double)angle : 0.0;
            int dir = -1;
            if (type == 32 || type == 33 || type == 43 || type == 44) {
                exitDeg = hasAngle ? (double)angle - 180.0 : 0.0;
                dir = 1;
            }
            exitDigit(roundabout(exitDeg, dir, exits), exitNo);
            break;
        }
        case 39: case 40: destination(0); break;
        case 41: destination(-1); break;
        case 42: destination(1); break;
        default: turnArrow(0); break;                         // straight, depart, name change, unknown
    }
}

}  // namespace
