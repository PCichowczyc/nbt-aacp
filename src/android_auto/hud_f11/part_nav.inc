// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: nav.state, whether a phone session runs, the unit and street texts

namespace {

struct Nav {
    int status, type, unit, type2, speedLimit, exitNo, seq; long long angle, dist; bool hasAngle; long mtime;
    std::string distText, road, road2, lanes, exits;
};
bool readNav(Nav& n) {
    struct stat st;
    if (stat(kNav, &st) != 0) return false;
    FILE* f = fopen(kNav, "r");
    if (!f) return false;
    n = Nav(); n.status = n.type = n.unit = n.speedLimit = n.exitNo = n.seq = 0; n.type2 = -1; n.angle = 0; n.dist = -1;
    n.hasAngle = false; n.mtime = (long)st.st_mtime;
    char line[300];
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!strncmp(line, "seq=", 4)) n.seq = atoi(line + 4);
        else if (!strncmp(line, "status=", 7)) n.status = atoi(line + 7);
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
        else if (!strncmp(line, "exitno=", 7)) n.exitNo = atoi(line + 7);   // the same, valinet's name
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
size_t chars(const std::string& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i) if (((unsigned char)s[i] & 0xC0) != 0x80) ++n;
    return n;
}
void replaceAll(std::string& s, const char* a, const char* b) {
    const size_t la = strlen(a), lb = strlen(b);
    for (size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + lb)) s.replace(p, la, b);
}
// a Polish street name (UTF-8) shortened before it is cut: common words abbreviated, given names and then the street
// type left out, a leading road number kept: "DW631 al. Jerzego Waszyngtona" becomes "DW631 Waszyngtona"
std::string shortenStreet(const std::string& in, size_t max) {
    std::string s = in;
    if (chars(s) <= max) return s;
    static const char* const words[][2] = {
        { "\xC5\x9Awi\xC4\x99tego ", "\xC5\x9Bw. " }, { "\xC5\x9Awi\xC4\x99tej ", "\xC5\x9Bw. " },
        { "\xC5\x9Awi\xC4\x99tych ", "\xC5\x9Bw. " }, { "Aleja ", "al. " }, { "aleja ", "al. " }, { "Aleje ", "al. " },
        { "Plac ", "pl. " }, { "plac ", "pl. " }, { "Osiedle ", "os. " }, { "osiedle ", "os. " }, { "ulica ", "" },
        { "Ulica ", "" }, { "ul. ", "" }, { "Genera\xC5\x82" "a ", "gen. " }, { "Ksi\xC4\x99" "dza ", "ks. " },
        { "Marsza\xC5\x82ka ", "marsz. " }, { "Profesora ", "prof. " }, { "Rzymskokatolicka ", "" } };
    for (size_t i = 0; i < sizeof(words) / sizeof(words[0]); ++i) replaceAll(s, words[i][0], words[i][1]);
    if (chars(s) <= max) return s;
    size_t i = 0, j;                                 // "DW631 ", "DK2 ", "S8 ", "A2 " before a name
    while (i < s.size() && i < 2 && isupper((unsigned char)s[i])) ++i;
    for (j = i; j < s.size() && isdigit((unsigned char)s[j]); ++j) {}
    std::string road;
    if (i > 0 && j > i && j + 1 < s.size() && s[j] == ' ') { road = s.substr(0, j + 1); s.erase(0, j + 1); }
    static const char* const types[] = { "al. ", "pl. ", "os. ", "rondo ", "Rondo ", "gen. ", "ks. " };
    std::string type;
    for (size_t k = 0; k < sizeof(types) / sizeof(types[0]); ++k)
        if (s.compare(0, strlen(types[k]), types[k]) == 0) { type = types[k]; s.erase(0, type.size()); break; }
    // given names in the genitive ("Jerzego ") before the surname
    for (size_t sp = s.find(' '); chars(road + type + s) > max && sp != std::string::npos && sp >= 3 &&
                                  s.compare(sp - 3, 3, "ego") == 0; sp = s.find(' '))
        s.erase(0, sp + 1);
    if (!road.empty() && chars(road + type + s) > max) type.clear();
    return road + type + s;
}
// the field shows about max characters (street-len, 14 by default) and cuts the rest; utf8: the UTF-16 path, which
// is measured in characters; a text still too long ends in "..."
std::string fitStreet(const std::string& in, bool utf8 = false, size_t max = 14) {
    std::string s = in;
    const char* longForms[] = { "stra\xDF" "e", "Stra\xDF" "e", "strasse", "Strasse", "stra\xC3\x9F" "e",
                                "Stra\xC3\x9F" "e" };
    for (int i = 0; i < 6; ++i) {                    // "...straße" becomes "...str."
        size_t p = s.find(longForms[i]);
        if (p != std::string::npos) s.replace(p, strlen(longForms[i]), i % 2 ? "Str." : "str.");
    }
    if (charAt(s, max, utf8) == s.size()) return s;
    if (s.compare(0, 9, "Richtung ") == 0) s.erase(0, 9);   // "Richtung Rhönstr." becomes "Rhönstr."
    const size_t colon = s.find(": ");               // "w kierunku: Mińska" becomes "Mińska"
    if (colon != std::string::npos && colon < 16) s.erase(0, colon + 2);
    if (charAt(s, max, utf8) == s.size()) return s;
    const size_t room = max - 3;                     // whole words when that keeps two thirds, then "..."
    size_t cut = s.rfind(' ', charAt(s, room, utf8));
    if (cut == std::string::npos || cut < charAt(s, room * 2 / 3, utf8)) cut = charAt(s, room, utf8);
    std::string r = s.substr(0, cut);
    while (!r.empty() && strchr(" -,.", r[r.size() - 1])) r.erase(r.size() - 1);
    return r + "...";
}

}  // namespace
