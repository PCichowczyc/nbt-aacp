// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 JayJay3071 and the NBT Android Auto contributors

// part of nbt_cluster.cpp's single translation unit: HUDTerminal commands, ISO-8859-15 text, polygons

namespace {

void visible(unsigned inst, bool on) {
    std::vector<uint8_t> b; put16(b, inst); b.push_back(on ? 1 : 0); send(0x204, b);
}
void swapInst(unsigned oldInst, unsigned newInst) {
    std::vector<uint8_t> b; put16(b, oldInst); put16(b, newInst); send(0x20E, b);
}
void clearInst(unsigned inst) { std::vector<uint8_t> b; put16(b, inst); send(0x220, b); }
void colour(unsigned inst, uint8_t c) { std::vector<uint8_t> b; put16(b, inst); b.push_back(c); send(0x21B, b); }
void lineWidth(unsigned inst, uint8_t w) { std::vector<uint8_t> b; put16(b, inst); b.push_back(w); send(0x219, b); }
void bar(int value) {
    std::vector<uint8_t> b; put16(b, kBar);
    b.push_back(0); b.push_back(0); b.push_back((uint8_t)(value >> 8)); b.push_back((uint8_t)value);   // i32 value
    b.push_back(2); send(0x227, b);
}
// Latin Extended-A letters ISO-8859-15 cannot hold (Polish, Czech, ...): closest ASCII, so road
// names stay readable instead of '?'. True diacritics need the UTF-16 cluster encoding (code 0x00).
char translit(unsigned cp) {
    switch (cp) {
        case 0x0104: return 'A'; case 0x0105: return 'a';   // A/a ogonek (PL)
        case 0x0106: return 'C'; case 0x0107: return 'c';   // C/c acute (PL)
        case 0x0118: return 'E'; case 0x0119: return 'e';   // E/e ogonek (PL)
        case 0x0141: return 'L'; case 0x0142: return 'l';   // L/l stroke (PL)
        case 0x0143: return 'N'; case 0x0144: return 'n';   // N/n acute (PL)
        case 0x015A: return 'S'; case 0x015B: return 's';   // S/s acute (PL)
        case 0x0179: return 'Z'; case 0x017A: return 'z';   // Z/z acute (PL)
        case 0x017B: return 'Z'; case 0x017C: return 'z';   // Z/z dot above (PL)
        case 0x010C: return 'C'; case 0x010D: return 'c';   // C/c caron (CZ/SK)
        case 0x010E: return 'D'; case 0x010F: return 'd';   // D/d caron (CZ)
        case 0x0110: return 'D'; case 0x0111: return 'd';   // D/d stroke (HR/SR)
        case 0x011A: return 'E'; case 0x011B: return 'e';   // E/e caron (CZ)
        case 0x0147: return 'N'; case 0x0148: return 'n';   // N/n caron (CZ/SK)
        case 0x0150: return 'O'; case 0x0151: return 'o';   // O/o double acute (HU)
        case 0x0158: return 'R'; case 0x0159: return 'r';   // R/r caron (CZ)
        case 0x0160: return 'S'; case 0x0161: return 's';   // S/s caron
        case 0x0164: return 'T'; case 0x0165: return 't';   // T/t caron (CZ/SK)
        case 0x016E: return 'U'; case 0x016F: return 'u';   // U/u ring (CZ)
        case 0x0170: return 'U'; case 0x0171: return 'u';   // U/u double acute (HU)
        case 0x017D: return 'Z'; case 0x017E: return 'z';   // Z/z caron
        default: return '?';
    }
}
// UTF-8 to ISO-8859-15: Latin-1 range and the euro directly, Latin Extended-A via translit()
std::string toIso(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { o += (char)c; ++i; continue; }
        unsigned cp = 0; size_t n = 0;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; } else { ++i; continue; }
        if (i + n > s.size()) break;
        for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n;
        if (cp >= 0xA0 && cp <= 0xFF) o += (char)cp; else if (cp == 0x20AC) o += (char)0xA4; else o += translit(cp);
    }
    return o;
}
// UTF-8 to UTF-16BE, for the cluster text encoding 0x00 (true diacritics such as Polish)
std::string toUtf16be(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        unsigned cp = 0; size_t n = 1;
        if (c < 0x80) cp = c;
        else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; } else { ++i; continue; }
        if (i + n > s.size()) break;
        for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n;
        if (cp > 0xFFFF) cp = '?';
        o += (char)(cp >> 8); o += (char)(cp & 0xFF);
    }
    return o;
}
// true when a UTF-8 text has a character ISO-8859-15 cannot hold as it is (Polish, Czech, CJK, ...): such a street
// goes as UTF-16 by itself, everything else byte for byte as before (valinet 343b96a)
bool needsUtf16(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = (unsigned char)s[i];
        unsigned cp = c; size_t n = 1;
        if (c < 0x80) { ++i; continue; }
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; n = 2; } else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; n = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; n = 4; } else { ++i; continue; }
        if (i + n > s.size()) break;
        for (size_t k = 1; k < n; ++k) cp = (cp << 6) | ((unsigned char)s[i + k] & 0x3F);
        i += n;
        if (!((cp >= 0xA0 && cp <= 0xFF) || cp == 0x20AC)) return true;
    }
    return false;
}
// encoding 0x01 is ISO-8859-15, or with utf16 the 0x00 UTF-16BE form for true diacritics; a UTF-16 text goes after an
// empty ISO one, so a cluster that refused it shows no street rather than the one before
void text(unsigned inst, const std::string& s, bool utf16 = false) {
    if (utf16) text(inst, "", false);
    std::vector<uint8_t> b; put16(b, inst);
    if (utf16) {
        b.push_back(0);
        std::string u = toUtf16be(s);
        for (size_t i = 0; i < u.size(); ++i) b.push_back((uint8_t)u[i]);
        b.push_back(0); b.push_back(0);
    } else {
        b.push_back(1);
        for (size_t i = 0; i < s.size(); ++i) b.push_back((uint8_t)s[i]);
        b.push_back(0);
    }
    send(0x210, b);
}

// outline of a thick path with an arrow head in plane 0x1F (y grows downwards)
struct Pt { int x, y; };
unsigned g_item = 0x80;
unsigned g_inst = kDraw;                             // instance the polygons go to
void polyline(const std::vector<Pt>& p, int type) {
    std::vector<uint8_t> b; put16(b, g_inst); put16(b, g_item++); b.push_back((uint8_t)type);
    b.push_back((uint8_t)p.size());
    for (size_t i = 0; i < p.size(); ++i) { put16(b, p[i].x); put16(b, p[i].y); }
    send(0x21D, b);
}

}  // namespace
