// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: the lane row, one sign per lane: a shaft with a branch for every
// direction (shapes 1 straight on, then left / right: 2 3 slight, 4 5 normal, 6 7 sharp, 8 9 u-turn)

namespace {

struct Lane { int all, take; };                      // its directions as bits, the one to take or -1
// a shape digit, then h for the direction to take; '/' between a lane's directions: "1o/5h,1o"
std::vector<Lane> parseLanes(const std::string& s) {
    std::vector<Lane> v;
    for (size_t i = 0; i < s.size();) {
        size_t e = s.find(',', i); if (e == std::string::npos) e = s.size();
        Lane l; l.all = 0; l.take = -1;
        for (size_t k = i; k + 1 < e; k += 3) {
            const int shape = s[k] >= '1' && s[k] <= '9' ? s[k] - '0' : 1;
            l.all |= 1 << shape;
            if (s[k + 1] == 'h') l.take = shape;
        }
        if (l.all) v.push_back(l);
        i = e + 1;
    }
    return v;
}
const double kShaft = 3, kFoot = 35;                 // half the shaft's width, its lower end
bool has(int all, int shape) { return ((all >> shape) & 1) != 0; }
bool isShared(int all) { return (all & (all - 1)) != 0; }
// straight on with two branches on one side: its head is smaller then, to leave them room
bool isCrowded(int all) {
    return has(all, 1) && (isShared(all & 0x154) || isShared(all & 0x2A8));
}
// the height where a direction leaves the shaft: below the head of straight on, several on one side below each other
double kneeOf(int all, int shape) {
    const int right = shape % 2; const bool ahead = has(all, 1);
    if (!isShared(all)) return shape >= 8 ? 14 : shape >= 6 ? 12 : 21;
    if (shape >= 8) return !ahead ? 6.5 : isCrowded(all) ? 14 : 19;
    if (shape >= 6) return has(all, 4 + right) ? 18 : ahead ? 19.5 : 14;
    if (shape >= 4) return has(all, 6 + right) ? 9 : has(all, 2 + right) || has(all, 8 + right) ? 26 : 23;
    return !has(all, 4 + right) ? (ahead ? 28 : 25) : ahead ? 23.5 : 18;
}
// a branch from its lower to its upper edge, as on the right side; endX: where the upper edge meets the shaft
void addBranch(std::vector<V>& o, int all, int shape, double endX, double side) {
    const bool shared = isShared(all);
    const bool side90 = shared && shape / 2 == 2;    // whole pixels, a neck before the head: else the HUD blurs it
    const double k = kneeOf(all, shape), h = kShaft, tip = side90 ? 7 : shared ? 6 : 8;
    const double wide = side90 ? (isCrowded(all) ? 5 : 6) : shared || shape >= 6 ? 5.5 : 7;
    std::vector<V> b;
    if (shape >= 8) {
        const double end = k + (shared ? 3 : 6);
        b.push_back(V{h, k + h}); b.push_back(V{10 - h, k + h}); b.push_back(V{10 - h, end});
        b.push_back(V{10 - wide, end}); b.push_back(V{10, end + tip}); b.push_back(V{10 + wide, end});
        b.push_back(V{10 + h, end}); b.push_back(V{10 + h, k - h}); b.push_back(V{endX, k - h});
    } else {
        const double a = (shape / 2) * 45 * kPi / 180, sn = sin(a), cs = cos(a);
        const double len = shape == 4 || shape == 5 ? (shared ? 10 : 7) : shared || shape >= 6 ? 11 : 7;
        const bool bevel = shape >= 6 && endX < 0;                          // else the corner is a long spike
        const double low = (h - h * cs) / sn, up = ((bevel ? 0 : endX) + h * cs) / sn;  // along the edges from the knee
        const V m = { sn * len, k - cs * len };                             // the head's middle
        b.push_back(V{h, k + h * sn - cs * low});
        b.push_back(V{m.x + cs * h, m.y + sn * h}); b.push_back(V{m.x + cs * wide, m.y + sn * wide});
        b.push_back(V{m.x + sn * tip, m.y - cs * tip});
        b.push_back(V{m.x - cs * wide, m.y - sn * wide}); b.push_back(V{m.x - cs * h, m.y - sn * h});
        b.push_back(V{bevel ? 0 : endX, k - h * sn - cs * up});
        if (bevel) b.push_back(V{endX, k});
    }
    for (size_t i = 0; i < b.size(); ++i) {
        const V q = b[side < 0 ? i : b.size() - 1 - i];
        o.push_back(V{q.x * side, q.y});
    }
}
// one side's branches among draw: up the left side (-1), down the right one (1)
void addSide(std::vector<V>& o, int all, int draw, double side) {
    std::vector<int> b;                              // the lowest first
    for (int i = side < 0 ? 2 : 3; i <= 9; i += 2) {
        if (!has(draw, i)) continue;
        size_t at = 0;
        while (at < b.size() && kneeOf(all, b[at]) > kneeOf(all, i)) ++at;
        b.insert(b.begin() + at, i);
    }
    const int others = side < 0 ? 0x2A8 : 0x154;     // the other side's shapes
    for (size_t i = 0; i < b.size(); ++i) {
        const size_t j = side < 0 ? i : b.size() - 1 - i;
        const bool top = j + 1 == b.size() && !has(draw, 1);
        addBranch(o, all, b[j], !top ? kShaft : (draw & others) ? 0 : -kShaft, side);
    }
}
// the outline of the directions draw in one piece, placed as in the lane with the directions all; x 0 = the shaft
std::vector<V> laneSign(int all, int draw) {
    const double base = isCrowded(all) ? 11 : 14, tip = base - 6, wide = isCrowded(all) ? 5.5 : 7;
    std::vector<V> o; o.push_back(V{-kShaft, kFoot});
    addSide(o, all, draw, -1);
    if (has(draw, 1)) {
        o.push_back(V{-kShaft, base}); o.push_back(V{-wide, base}); o.push_back(V{0, base - tip});
        o.push_back(V{wide, base}); o.push_back(V{kShaft, base});
    }
    addSide(o, all, draw, 1);
    o.push_back(V{kShaft, kFoot});
    return o;
}
std::vector<V> placed(const std::vector<V>& sign, double x, double scale) {
    std::vector<V> o;
    for (size_t i = 0; i < sign.size(); ++i)
        o.push_back(V{x + sign[i].x * scale, kFoot - (kFoot - sign[i].y) * scale});
    return o;
}
void drawSign(const std::vector<V>& sign, int type) {
    std::vector<Pt> o;
    for (size_t i = 0; i < sign.size(); ++i) o.push_back(P(sign[i].x, sign[i].y));
    if (type == 2) o.push_back(o[0]);
    polyline(o, type);
}
int laneLine();                                      // nbt_cluster.cpp: the file "lane-line", else kLaneLine
double edge(const std::vector<V>& sign, double side) {   // how far it reaches to that side
    double m = 0; for (size_t i = 0; i < sign.size(); ++i) if (sign[i].x * side > m) m = sign[i].x * side;
    return m + 1.5;                                  // half the outline
}
// the lanes in the flat strip 0x23 (cluster 283 x 40, HUD 208 x 32) above the info line: a direction to take is filled,
// the others an outline (grey was invisible); each as wide as it needs, all smaller when they don't fit
void drawLanes(const std::vector<Lane>& lanes) {
    const double room = g_toHud ? 202 : 277, middle = g_toHud ? 104 : 141;
    const size_t n = lanes.size();
    double sum = 0;
    for (size_t i = 0; i < n; ++i) {
        const std::vector<V> sign = laneSign(lanes[i].all, lanes[i].all);
        sum += edge(sign, -1) + edge(sign, 1);
    }
    double gap = n > 1 ? (room - sum) / (n - 1) : 0, scale = 1;
    if (gap > 13) gap = 13;
    if (gap < 4) { gap = 4; scale = (room - gap * (n - 1)) / sum; if (scale > 1) scale = 1; }
    g_inst = kLanes; g_item = 0x80; clearInst(kLanes); colour(kLanes, kColour); lineWidth(kLanes, (uint8_t)laneLine());
    double x = middle - (sum * scale + gap * (n - 1)) / 2;
    for (size_t i = 0; i < n; ++i) {
        const Lane l = lanes[i];
        const std::vector<V> sign = laneSign(l.all, l.all);
        x += edge(sign, -1) * scale;
        const double at = floor(x + 0.5);            // the same rounding left and right of the shaft
        const std::vector<V> whole = placed(sign, at, scale);
        if (l.take < 0) drawSign(whole, 2);
        else {
            const std::vector<V> taken = placed(laneSign(l.all, 1 << l.take), at, scale);
            if (isShared(l.all)) drawRest(whole, taken);
            drawSign(taken, 3);
        }
        x += edge(sign, 1) * scale + gap;
    }
    g_inst = kDraw;
}

}  // namespace
