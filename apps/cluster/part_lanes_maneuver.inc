// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: the 6WB maneuver drawing

namespace {

// the finish: a waving chequered flag; side 1 / -1: right / left of the road, which is a slim arrow then
const double kSquare = 11;
double wave(int k) { return 3.5 * sin(k * 1.25); }
void destination(int side) {
    const double x0 = 92 + side * 28, y0 = Y(74), q = kSquare, h = g_hudArrow ? 10.5 : 14;
    std::vector<Pt> pole; pole.push_back(P(x0 - 2, y0 - 5)); pole.push_back(P(x0 - 2, Y(168))); stroke(pole, 1.8);
    if (side) {
        std::vector<V> road; road.push_back(V{116.0 - side * 28, Y(168)}); road.push_back(V{116.0 - side * 28, Y(96)});
        arrowOutline(road, 2.5, 14, 9);
    }
    for (int r = 0; r < 4; ++r)
        for (int k = r % 2; k < 5; k += 2) {
            const double l = x0 + k * q, t = y0 + r * h, a = wave(k), b = wave(k + 1);
            std::vector<Pt> sq; sq.push_back(P(l, t + a)); sq.push_back(P(l + q, t + b));
            sq.push_back(P(l + q, t + h + b)); sq.push_back(P(l, t + h + a)); polyline(sq, 3);
        }
    for (int e = 0; e < 2; ++e) {                    // its upper and lower edge
        const double y = y0 + e * 4 * h, d = e ? 1.5 : -1.5;
        std::vector<Pt> o;
        for (int k = 0; k <= 5; ++k) o.push_back(P(x0 + k * q, y + wave(k)));
        for (int k = 5; k >= 0; --k) o.push_back(P(x0 + k * q, y + d + wave(k)));
        polyline(o, 3);
    }
    std::vector<Pt> end; end.push_back(P(x0 + 5 * q, y0 + wave(5))); end.push_back(P(x0 + 5 * q, y0 + 4 * h + wave(5)));
    stroke(end, 0.8);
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
        case 5: case 21: turnArrow(-45); break;              // slight left, exit slightly left
        case 6: case 22: turnArrow(45); break;               // slight right, exit slightly right
        case 7: turnArrow(-90); break;                       // turn left
        case 8: turnArrow(90); break;                        // turn right
        case 9: turnArrow(-135); break;                      // sharp left
        case 10: turnArrow(135); break;                      // sharp right
        case 11: uTurn(true); break;
        case 12: uTurn(false); break;
        case 23: case 27: rampArrow(-1); break;              // exit left, merge left
        case 24: case 28: rampArrow(1); break;               // exit right, merge right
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
            if (!hasAngle && !exitNo && (type == 43 || type == 45)) { roundEntry(dir); break; }
            if (!hasAngle && !exitNo && (type == 44 || type == 46)) { roundExit(dir); break; }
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
