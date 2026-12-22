// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: a lane sign's outline without the part of the direction to take,
// so the filled arrow has no line around it and the other branches start at its edge

namespace {

double lineDist(double px, double py, double ax, double ay, double bx, double by);   // part_picture.inc
bool isInside(const std::vector<V>& shape, V p) {
    bool odd = false;
    for (size_t i = 0, j = shape.size() - 1; i < shape.size(); j = i++) {
        const V a = shape[i], b = shape[j];
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) odd = !odd;
    }
    return odd;
}
double edgeDist(const std::vector<V>& shape, V p) {
    double best = 1e9;
    for (size_t i = 0, j = shape.size() - 1; i < shape.size(); j = i++) {
        const double d = lineDist(p.x, p.y, shape[j].x, shape[j].y, shape[i].x, shape[i].y);
        if (d < best) best = d;
    }
    return best;
}
void endLine(std::vector<V>& line) {
    std::vector<Pt> o;
    double length = 0;
    for (size_t i = 0; i < line.size(); ++i) {
        if (i > 0) length += fabs(line[i].x - line[i - 1].x) + fabs(line[i].y - line[i - 1].y);
        o.push_back(P(line[i].x, line[i].y));
    }
    line.clear();
    if (length > 2) polyline(o, 2);
}
void drawRest(const std::vector<V>& sign, const std::vector<V>& taken) {
    std::vector<V> line;
    for (size_t i = 0; i + 1 < sign.size(); ++i) {
        const V a = sign[i], b = sign[i + 1];
        const int steps = 1 + (int)floor((fabs(b.x - a.x) + fabs(b.y - a.y)) * 2);
        V last = a;
        for (int k = 0; k <= steps; ++k) {
            const double t = (double)k / steps;
            const V p = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
            const bool open = edgeDist(taken, p) > 1.5 && !isInside(taken, p);
            if (open && (line.empty() || k == steps)) line.push_back(p);
            if (!open && !line.empty()) { line.push_back(last); endLine(line); }
            last = p;
        }
    }
    endLine(line);
}

}  // namespace
