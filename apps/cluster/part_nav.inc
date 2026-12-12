// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: nav.state, whether a phone session runs, the unit and street texts

namespace {

struct Nav {
    int status, type, unit, type2, speedLimit, exitNo; long long angle, dist; bool hasAngle; long mtime;
    std::string distText, road, road2, lanes, exits;
};
bool readNav(Nav& n) {
    struct stat st;
    if (stat(kNav, &st) != 0) return false;
    FILE* f = fopen(kNav, "r");
    if (!f) return false;
    n = Nav(); n.status = n.type = n.unit = n.speedLimit = n.exitNo = 0; n.type2 = -1; n.angle = 0; n.dist = -1;
    n.hasAngle = false; n.mtime = (long)st.st_mtime;
    char line[300];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!strncmp(line, "status=", 7)) n.status = atoi(line + 7);
        else if (!strncmp(line, "type=", 5)) n.type = atoi(line + 5);
        else if (!strncmp(line, "angle=", 6)) n.angle = atoll(line + 6);
        else if (!strncmp(line, "has_angle=", 10)) n.hasAngle = atoi(line + 10) != 0;
        else if (!strncmp(line, "dist_m=", 7)) n.dist = atoll(line + 7);
        else if (!strncmp(line, "dist_text=", 10)) n.distText = line + 10;
        else if (!strncmp(line, "unit=", 5)) n.unit = atoi(line + 5);
        else if (!strncmp(line, "road=", 5)) n.road = line + 5;
        else if (!strncmp(line, "type2=", 6)) n.type2 = atoi(line + 6);
        else if (!strncmp(line, "road2=", 6)) n.road2 = line + 6;
        else if (!strncmp(line, "lanes=", 6)) n.lanes = line + 6;
        else if (!strncmp(line, "exits=", 6)) n.exits = line + 6;
        else if (!strncmp(line, "exit=", 5)) n.exitNo = atoi(line + 5);   // roundabout exit number (Android Auto)
    }
    fclose(f);
    return true;
}
bool aaRunning() {
    FILE* f = fopen(kAaState, "r");
    if (!f) return false;
    char buf[160]; size_t n = fread(buf, 1, sizeof(buf) - 1, f); fclose(f); buf[n] = 0;
    return strstr(buf, "state=running") != 0;
}
std::string unitText(int u) {
    switch (u) {
        case 1: return "m"; case 2: case 3: return "km"; case 4: case 5: return "mi"; case 6: return "ft";
        case 7: return "yd"; default: return "";
    }
}
// byte offset of character k (UTF-8 counts lead bytes only), or the length when the text is shorter
size_t charAt(const std::string& s, size_t k, bool utf8) {
    if (!utf8) return k < s.size() ? k : s.size();
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i)
        if (((unsigned char)s[i] & 0xC0) != 0x80) { if (n == k) return i; ++n; }
    return s.size();
}
// the field shows about 15 characters and cuts on the left; utf8: the UTF-16 path, which is measured in characters
std::string fitStreet(const std::string& in, bool utf8 = false) {
    std::string s = in;
    const char* longForms[] = { "stra\xDF" "e", "Stra\xDF" "e", "strasse", "Strasse", "stra\xC3\x9F" "e",
                                "Stra\xC3\x9F" "e" };
    for (int i = 0; i < 6; ++i) {                    // "...straße" becomes "...str."
        size_t p = s.find(longForms[i]);
        if (p != std::string::npos) s.replace(p, strlen(longForms[i]), i % 2 ? "Str." : "str.");
    }
    if (charAt(s, 15, utf8) == s.size()) return s;
    if (s.compare(0, 9, "Richtung ") == 0) s.erase(0, 9);   // "Richtung Rhönstr." becomes "Rhönstr."
    const size_t colon = s.find(": ");               // "w kierunku: Mińska" becomes "Mińska"
    if (colon != std::string::npos && colon < 16) s.erase(0, colon + 2);
    if (charAt(s, 15, utf8) == s.size()) return s;
    size_t cut = s.rfind(' ', charAt(s, 15, utf8));  // whole words only
    if (cut == std::string::npos || cut < charAt(s, 6, utf8)) cut = charAt(s, 14, utf8);
    std::string r = s.substr(0, cut);
    while (!r.empty() && (r[r.size() - 1] == ' ' || r[r.size() - 1] == '-')) r.erase(r.size() - 1);
    return r;
}

}  // namespace
