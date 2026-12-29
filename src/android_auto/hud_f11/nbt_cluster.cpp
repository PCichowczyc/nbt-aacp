// nbt_cluster: Android Auto turn-by-turn in the 6WA and 6WB instrument clusters over MOST (see README.md)
// usage: nbt_cluster [--seconds N]; needs LD_LIBRARY_PATH=/opt/sys/lib:/lib:/usr/lib (DSI library)
#include "most/client.hpp"
#include <ctype.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <string>
#include <vector>
#include "ram3_package.h"
#include "ram3_screen.h"

#include "part_link.inc"
namespace {

void onMsg(const nbt::most::View& m, nbt::most::MsgClass cls, void*) {
    if (m.fblock == kFb && m.src == kKombi && m.fkt == 0x000 && m.op == 0xC && !g_probeFktDone) {
        // FktIDs answer: packed 12-bit values; 6WB has C01..C0A, 6WA C03..C0A (see README.md, Cluster models)
        const size_t nvals = (m.len * 2) / 3;
        int hasC01 = 0;
        for (size_t k = 1; k + 1 < nvals; k += 2) {
            const size_t b0 = (3 * k) / 2, b1 = (3 * (k + 1)) / 2;
            const unsigned s = (k & 1) ? ((((unsigned)m.data[b0] & 0x0Fu) << 8) | m.data[b0 + 1])
                                       : (((unsigned)m.data[b0] << 4) | (m.data[b0 + 1] >> 4));
            const unsigned e = ((k + 1) & 1) ? ((((unsigned)m.data[b1] & 0x0Fu) << 8) | m.data[b1 + 1])
                                             : (((unsigned)m.data[b1] << 4) | (m.data[b1 + 1] >> 4));
            if (0xC01u >= s && 0xC01u <= e) hasC01 = 1;
        }
        g_probeFktHasC01 = hasC01;
        g_probeFktDone = 1;
    }
    if (m.fblock == kFb && m.src == kKombi && m.fkt == 0xC04 && (m.op == 0xD || m.op == 0xF) && g_probeC04 < 0)
        g_probeC04 = (m.op == 0xD) ? 1 : 0;
    if (g_benchInst && m.fblock == kFb && m.fkt == 0xC05) {
        if (cls == nbt::most::kTxStatus) printf("[bench] transmit status %u\n", (unsigned)m.varVal);
        else if (m.src == kKombi && m.len >= 2 && (unsigned)((m.data[0] << 8) | m.data[1]) == g_benchInst
                 && g_benchOp < 0) {
            g_benchT = nowMs(); g_benchOp = m.op;
        }
    }
    if (g_probe && m.fblock == kFb && m.src == kKombi && (m.fkt >= 0xC00 || m.fkt == 0x300 || m.op != 0xD)) {
        char hex[100] = ""; size_t o = 0;
        for (size_t i = 0; i < m.len && i < 24; ++i) o += snprintf(hex + o, sizeof(hex) - o, "%02X ", m.data[i]);
        printf("[bmp] answer fkt %03X op %X tx %u len %u: %s\n", m.fkt, m.op, m.txType, (unsigned)m.len, hex);
    }
    const bool tracing = m.fblock == kFb && m.src == kKombi && (m.fkt == 0x210 || m.fkt == 0x227)
                         && access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/cluster-trace", F_OK) == 0;
    if (tracing && m.op != 0xD)   // a text the HUD refused or could not take
        printf("[cluster] %lld ms: HUD answer op %X to fkt %03X inst %u\n", nowMs(), m.op, m.fkt, (unsigned)m.inst);
    if (m.fblock != kFb || m.src != kKombi || m.op != 0xD) return;
    const long long t = nowMs();
    bool ours = false;
    long long sentAt = 0;
    pthread_mutex_lock(&g_mx);
    for (unsigned i = 0; i < 128 && !ours; ++i) {
        Pending& p = g_pend[i];
        if (!p.used && p.fkt == m.fkt && p.term == m.inst && t - p.t < 8000
            && (m.len < 2 || (m.data[0] == p.inst0 && m.data[1] == p.inst1))) {
            p.used = true; ours = true; sentAt = p.t;
        }
    }
    pthread_mutex_unlock(&g_mx);
    if (tracing && ours)          // when the HUD confirmed our text: tells a slow bus from a slow display
        printf("[cluster] %lld ms: HUD took fkt %03X inst %u after %lld ms\n", t, m.fkt, (unsigned)m.inst, t - sentAt);
    if (!ours) {
        // the iDrive navigation draws in bursts; only several foreign drawing results within 3 s count, because single
        // stray results made us yield wrongly
        static long long first = 0; static unsigned count = 0;
        const bool drawing = m.fkt == 0x21D || m.fkt == 0x20E || m.fkt == 0xC06 || m.fkt == 0x227 || m.fkt == 0xC09;
        if (t - first > 3000) { first = t; count = 0; }
        if (drawing) ++count;
        static long long lastLog = 0;
        if (t - lastLog > 1000) {
            lastLog = t;
            printf("[cluster] foreign result fkt %03X inst %u len %u: %02X %02X %02X %02X (count %u)\n", m.fkt,
                   (unsigned)m.inst, (unsigned)m.len,
                   m.len > 0 ? m.data[0] : 0, m.len > 1 ? m.data[1] : 0, m.len > 2 ? m.data[2] : 0,
                   m.len > 3 ? m.data[3] : 0, count);
        }
        if (count >= 4) { g_bmwUntil = t + 20000; ++g_bmwResults; }
    }
}
}  // namespace

#include "part_commands.inc"
#include "part_arrow.inc"
#include "part_junction.inc"
#include "part_arrow_6wa.inc"
#include "part_detect.inc"
#include "part_lane_rest.inc"
#include "part_lanes.inc"
#include "part_lanes_maneuver.inc"
#include "part_nav.inc"
#include "part_bitmap.inc"
#include "part_picture.inc"
#include "part_road.inc"
#include "part_bmp_probe.inc"
#include "part_map_picture.inc"
#include "part_bench.inc"

// User off-switch: the file "cluster-off" in the package RW folder keeps Android Auto's
// turn-by-turn off the cluster. Checked live each loop, so it toggles without a restart.
// iDrive Settings > Navigation > "Show directions in cluster / HUD" unticked: neither the cluster nor the HUD, live too.
static bool navOff() {
    return access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/cluster-nav-off", F_OK) == 0;
}
static bool clusterOff() {
    return navOff() || access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/cluster-off", F_OK) == 0;
}
// Street text encoding, checked live: a street ISO-8859-15 cannot hold goes as UTF-16 (true Polish letters) by itself;
// the file "cluster-latin" keeps ISO-8859-15 with transliteration, "cluster-utf16" sends every street as UTF-16.
static bool utf16Text(const std::string& road) {
    const char* const rt = "/var/opt/hmi/data/rw/NbtAndroidAutoRT/";
    if (access((std::string(rt) + "cluster-latin").c_str(), F_OK) == 0) return false;
    return access((std::string(rt) + "cluster-utf16").c_str(), F_OK) == 0 || needsUtf16(road);
}
// the street field's characters: the file "street-len" (8 to 40), else 24 (layout 3 showed ~26 characters); read live
static size_t streetLen() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/street-len", "r");
    if (!f) return 24;
    int v = 24;
    if (fscanf(f, "%d", &v) != 1) v = 24;
    fclose(f);
    return v < 8 ? 8 : v > 40 ? 40 : (size_t)v;
}
// the file "cluster-trace": the time of each new nav.state and of each distance sent, to find a lag
static bool traceOn() { return access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/cluster-trace", F_OK) == 0; }
// Opt-in HUD: the file "hud" mirrors Android Auto's turn-by-turn onto the windscreen head-up display 82/02.
static bool hudOn() {
    return !navOff() && access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud", F_OK) == 0;
}
// HUD maneuver-arrow palette index, from the file "hud-colour" (a decimal number), default white.
static int hudColour() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud-colour", "r");
    if (!f) return kHudColour;
    int v = kHudColour; if (fscanf(f, "%d", &v) != 1) v = kHudColour; fclose(f);
    return v;
}
// the HUD container's layout (C07 [0x17][0x17][mode], as the iDrive navigation sends it): 3 puts the street beside
// the distance bar with room for ~24 letters, 1 is the narrow one; the file "hud-layout" overrides it
static int hudLayout() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud-layout", "r");
    if (!f) return 3;
    int v = 3; if (fscanf(f, "%d", &v) != 1 || v < 0 || v > 3) v = 3; fclose(f);
    return v;
}
// the roundabout arrow's outline colour on the HUD: 6, orange by day and white at night (the arrow's 4 the other
// way round); the file "hud-halo" overrides it with a palette index, -1 = no outline
static int hudHalo() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud-halo", "r");
    if (!f) return 6;
    int v = 6; if (fscanf(f, "%d", &v) != 1) v = 6; fclose(f);
    return v >= 0 && v < 256 ? v : -1;
}
// the lane outlines' width: the file "lane-line" (1 to 6), else kLaneLine; read at each new lane row
namespace {
int laneLine() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/lane-line", "r");
    if (!f) return kLaneLine;
    int v = kLaneLine; if (fscanf(f, "%d", &v) != 1 || v < 1 || v > 6) v = kLaneLine; fclose(f);
    return v;
}
}  // namespace
// HUD arrow fit (scale offsetX offsetY) from the file "hud-geom", for tuning the plane without a rebuild.
static void loadHudGeom() {
    FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud-geom", "r");
    if (!f) return;
    double s = 1.0, ox = 0.0, oy = 0.0;
    if (fscanf(f, "%lf %lf %lf", &s, &ox, &oy) == 3) { g_hudScale = s; g_hudOx = ox; g_hudOy = oy; }
    fclose(f);
}
// Sends inside one scope go to a single terminal; the targets from before come back at the scope's end.
struct Only {
    bool c, h;
    explicit Only(bool cluster) : c(g_toCluster), h(g_toHud) { if (cluster) g_toHud = false; else g_toCluster = false; }
    ~Only() { g_toCluster = c; g_toHud = h; }
};
// The cluster hides its container to show the gauges again; the HUD keeps 0x17 so its own layer repaints.
void hideArea() {
    Only c(true); visible(kArea, false);
}
// Takes our guidance off. The HUD only loses what we showed there, so the iDrive navigation finds its handles as it
// left them (road icons and the second plane buffer are the cluster's alone here).
void hideNav() {
    if (g_6wa) {
        visible(k6waDist, false); visible(k6waUnit, false);
        clearInst(k6waDrawA); clearInst(k6waDrawB);
        visible(k6waArea, false);
        return;
    }
    clearInst(kDraw); text(kStreet, ""); text(kDist, ""); text(kUnit, "");
    clearInst(kLanes); visible(kLanes, false); visible(kBar, false);
    { Only c(true); visible(kIconA, false); visible(kIconB, false); }
    hideArea();
}
// One terminal's maneuver arrow: its own palette index, and on the HUD the fit to its smaller plane.
void arrowPass(int big, const Nav& n, uint8_t colourIdx, bool hudFit) {
    g_inst = kDraw; g_item = 0x80;
    if (hudFit) visible(kDraw, false);               // the HUD shows each polygon as it comes: the picture whole
    clearInst(kDraw); colour(kDraw, colourIdx); lineWidth(kDraw, hudFit ? 0 : kLine);
    g_hudArrow = hudFit; g_fill = colourIdx; g_halo = hudFit ? hudHalo() : -1;
    // the file "exit-number-off" (iDrive Settings): roundabouts without their exit number
    const bool exitNo = access("/var/opt/hmi/data/rw/NbtAndroidAutoRT/exit-number-off", F_OK) != 0;
    drawManeuver(big, n.hasAngle, n.angle, n.exits, exitNo ? n.exitNo : 0);
    g_hudArrow = false;
    if (hudFit) visible(kDraw, true);
}
// Which terminals get the guidance. The HUD uses the 6WB handle map, so a 6WA car keeps it off.
static void pickTargets(bool hudArg) {
    g_toCluster = !clusterOff();
    g_toHud = (hudArg || hudOn()) && !g_6wa;
    if (navOff()) printf("[cluster] directions switched off in Settings\n");
    else if (!g_toCluster) printf("[cluster] cluster-off flag set: Android Auto nav stays off the cluster\n");
    if (g_6wa && (hudArg || hudOn())) printf("[cluster] HUD flag ignored: the HUD needs the 6WB handle map\n");
    if (!g_toHud) return;
    printf("[cluster] HUD enabled: mirroring Android Auto nav to the head-up display 82/02\n");
    loadHudGeom();
}

int main(int argc, char** argv) {
    long seconds = 0;
    bool demo = false, frames = false, doBench = false, doBench2 = false, doMapDemo = false; unsigned mapInst = 0x21;
    int forceCluster = 0;   // 0 auto, 1 = 6WA, 2 = 6WB
    bool hud = false;       // --hud: draw to the HUD terminal 82/02 instead of the cluster 82/00
    bool tour = false;
    bool doPalette = false;   // --palette: 16 colour swatches in the arrow area, to read a terminal's palette
    int bmpVariant = -1; unsigned bmpInst = 0x18; std::string bmpRoad = "A66";
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--seconds") && i + 1 < argc) seconds = atol(argv[++i]);
        else if (!strcmp(argv[i], "--6wa")) forceCluster = 1;
        else if (!strcmp(argv[i], "--6wb")) forceCluster = 2;
        else if (!strcmp(argv[i], "--frames")) frames = true;   // test frames in the drawing areas 0x1D, 0x21, 0x23
        else if (!strcmp(argv[i], "--bench")) doBench = true;
        else if (!strcmp(argv[i], "--bench2")) doBench2 = true;
        else if (!strcmp(argv[i], "--mapdemo")) doMapDemo = true;   // with --seconds
        else if (!strcmp(argv[i], "--mapinst") && i + 1 < argc)
            mapInst = (unsigned)strtoul(argv[++i], 0, 16);   // area for --mapdemo, in hex
        else if (!strcmp(argv[i], "--demo")) demo = true;   // fixed test data instead of the phone (with --seconds)
        else if (!strcmp(argv[i], "--tour")) demo = tour = true;   // the demo, cycling through the maneuver kinds
        else if (!strcmp(argv[i], "--hud")) hud = true;   // draw to the HUD terminal 82/02
        else if (!strcmp(argv[i], "--palette")) doPalette = true;   // colour swatches, with --hud and --seconds
        else if (!strcmp(argv[i], "--bmp") && i + 3 < argc) {   // --bmp VARIANT INST(hex) ROAD   e.g. --bmp 1 18 A66
            bmpVariant = atoi(argv[++i]); bmpInst = (unsigned)strtoul(argv[++i], 0, 16); bmpRoad = argv[++i];
        }
        else { fprintf(stderr, "usage: %s [--seconds N] | --bmp VARIANT INST ROAD\n", argv[0]); return 2; }
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    signal(SIGTERM, onSignal); signal(SIGINT, onSignal); signal(SIGPIPE, SIG_IGN);
    if (!g_most.setTap(&onMsg, NULL) || !g_most.start("NBTPROJ_CLUSTER")) return 3;
    for (int w = 0; w < 50 && g_most.state() != nbt::most::kUp && !g_stop; ++w) usleep(100000);
    if (g_most.state() != nbt::most::kUp) { printf("[cluster] MOST link not up\n"); return 3; }
    printf("[cluster] v2 up, own device 0x%04X\n", g_most.deviceId());
    if (forceCluster == 1) { g_6wa = true; printf("[cluster] forced 6WA\n"); }
    else if (forceCluster == 2) { g_6wa = false; printf("[cluster] forced 6WB\n"); }
    else detectCluster();
    pickTargets(hud);
    if (doBench) { bench(); fflush(stdout); _exit(0); }
    if (doBench2) { bench2(); fflush(stdout); _exit(0); }
    if (doMapDemo) { mapDemo(seconds ? seconds : 40, mapInst); fflush(stdout); _exit(0); }
    if (frames) {
        // frame around each area with a mark (an X in 0x21, a middle line in 0x23, nothing in 0x1D)
        g_probe = true;
        struct F { unsigned inst, w, h; int mark; } fs[3] = { { 0x21, 221, 158, 1 }, { 0x23, 283, 40, 2 },
                                                              { 0x1D, 145, 44, 0 } };
        visible(kArea, true);
        for (int i = 0; i < 3; ++i) {
            const F& f = fs[i];
            g_inst = f.inst; g_item = 0x80;
            clearInst(f.inst); colour(f.inst, kColour); lineWidth(f.inst, kLine);
            // frame 5 px inside, because lines on the very edge are cut off, and 1 to 3 filled squares in the middle
            const int m = 5;
            std::vector<Pt> r; r.push_back(P(m, m)); r.push_back(P(f.w - 1 - m, m));
            r.push_back(P(f.w - 1 - m, f.h - 1 - m));
            r.push_back(P(m, f.h - 1 - m)); r.push_back(P(m, m));
            polyline(r, 2);
            const int count = f.mark == 1 ? 1 : f.mark == 2 ? 2 : 3, sz = 12;
            for (int q = 0; q < count; ++q) {
                const int cx = (int)f.w / 2 + (q - (count - 1) / 2.0) * (sz + 8), cy = (int)f.h / 2;
                std::vector<Pt> s; s.push_back(P(cx - sz / 2, cy - sz / 2)); s.push_back(P(cx + sz / 2, cy - sz / 2));
                s.push_back(P(cx + sz / 2, cy + sz / 2)); s.push_back(P(cx - sz / 2, cy + sz / 2));
                polyline(s, 3);
            }
            visible(f.inst, true);
        }
        printf("[frames] drawn, holding %ld s\n", seconds ? seconds : 60);
        for (long i = 0; i < (seconds ? seconds : 60) * 10 && !g_stop; ++i) usleep(100000);
        for (int i = 0; i < 3; ++i) { clearInst(fs[i].inst); Only c(true); visible(fs[i].inst, false); }
        hideArea();
        printf("[frames] done\n"); fflush(stdout); _exit(0);
    }
    if (doPalette) {
        g_probe = true;
        visible(kArea, true); visible(kDraw, true); visible(kDist, true); lineWidth(kDraw, 0);
        const long total = seconds ? seconds : 48;
        const long long t0 = nowMs();
        int shown = -1;
        while (!g_stop && nowMs() - t0 < total * 1000LL) {
            const int i = (int)(((nowMs() - t0) / 3000) % 16);   // one colour every 3 s
            if (i != shown) {
                char lbl[8]; snprintf(lbl, sizeof(lbl), "%d", i);
                text(kDist, lbl);
                clearInst(kDraw); colour(kDraw, (uint8_t)i); g_inst = kDraw; g_item = 0x80;
                std::vector<Pt> r; r.push_back(P(10, 10)); r.push_back(P(200, 10));
                r.push_back(P(200, 120)); r.push_back(P(10, 120)); r.push_back(P(10, 10));
                polyline(r, 3);
                printf("[palette] index %d\n", i); shown = i;
            }
            usleep(100000);
        }
        clearInst(kDraw); text(kDist, ""); hideArea();
        printf("[palette] done\n"); fflush(stdout); _exit(0);
    }
    if (bmpVariant >= 0) {
        g_probe = true;
        const bool autobahn = bmpRoad.size() > 1 && bmpRoad[0] == 'A';
        bmpProbe(bmpVariant, bmpInst, autobahn, bmpRoad.substr(1), (uint8_t)(0x40 + bmpVariant));
        for (int i = 0; i < 40 && !g_stop; ++i) usleep(100000);
        printf("[bmp] done\n"); fflush(stdout); _exit(0);
    }

    const long long t0 = nowMs();
    bool shown = false, barShown = false;
    unsigned cur6waBuf = k6waDrawB;   // 6WA: next draw goes into the other buffer, then 20E swaps to it
    int drawn = -1000, drawnExitNo = 0; long long drawnAngle = -999; std::string drawnExits, drawnLanes;
    std::string shownStreet = "\x01", shownDist = "\x01", shownUnit = "\x01", shownShield;
    int lastBar = -1; unsigned lastBmw = 0;
    while (!g_stop && (!seconds || nowMs() - t0 < seconds * 1000LL)) {
        const long long t = nowMs();
        Nav n;
        bool haveNav;
        if (demo) {                                       // keep right onto the motorway, 2 of 4 lanes, counting down
            n = Nav(); haveNav = true; n.mtime = (long)time(0);
            n.status = 1; n.type = 4; n.hasAngle = false; n.angle = 0; n.unit = 1; n.type2 = -1;
            n.dist = 800 - ((t - t0) / 1000 * 25) % 800;
            char d[16]; snprintf(d, sizeof(d), "%lld", n.dist); n.distText = d;
            n.road = ((t - t0) / 20000) % 2 ? "B 40 Fulda" : "A 66 Frankfurt";   // shield changes every 20 s
            n.lanes = "1o,1o,3h,3h"; n.speedLimit = 50;
            if (tour) {                                   // --tour: a new maneuver every 6 s
                static const int ty[] = { 4, 7, 8, 35, 11, 39 };
                const int k = (int)(((t - t0) / 6000) % 6);
                n.type = ty[k]; n.hasAngle = ty[k] == 35; n.angle = 270; n.exits = ty[k] == 35 ? "90,180,270" : "";
                n.exitNo = ty[k] == 35 ? 3 : 0;
            }
        } else haveNav = readNav(n);
        static int tracedSeq = -1;
        if (haveNav && n.seq != tracedSeq) {   // hud-tx: try another transmission type without a rebuild
            FILE* f = fopen("/var/opt/hmi/data/rw/NbtAndroidAutoRT/hud-tx", "r");
            unsigned v = 0;
            if (f) { if (fscanf(f, "%u", &v) != 1 || v > 4) v = 0; fclose(f); }
            if (v != g_hudTx) { printf("[cluster] HUD transmission type %u\n", v); g_hudTx = v; }
        }
        if (haveNav && n.seq != tracedSeq && traceOn())
            printf("[cluster] %lld ms: nav.state seq %d, %lld m '%s'\n", t, n.seq, n.dist, n.distText.c_str());
        if (haveNav) tracedSeq = n.seq;
        // the phone updates the position about every second while it guides
        const bool fresh = haveNav && time(0) - n.mtime < 15;
        const bool bmw = t < g_bmwUntil;
        if (g_bmwResults != lastBmw) {
            if (!bmw || shown) printf("[cluster] iDrive navigation draws: yielding\n");
            lastBmw = g_bmwResults;
        }
        // the flag files are read live: a change takes the guidance off the old terminals, the next turn shows it anew
        if (!clusterOff() != g_toCluster || ((hud || hudOn()) && !g_6wa) != g_toHud) {
            if (shown && !bmw) hideNav();
            shown = false;
            pickTargets(hud);
        }
        const bool want = !bmw && fresh && (n.status == 1 || n.status == 3) && (demo || aaRunning())
                          && (g_toCluster || g_toHud);
        if (want && !shown) {
            printf("[cluster] show (%s navigation active)\n", g_6wa ? "6WA" : "6WB");
            if (g_6wa) {
                clearInst(k6waDrawA); clearInst(k6waDrawB);
                visible(k6waArea, true); visible(k6waDist, true); visible(k6waUnit, true);
                cur6waBuf = k6waDrawB;
            } else {
                // the second plane and lane buffers are hidden on the cluster only: on the HUD they are the iDrive
                // navigation's double buffers, which it swaps itself
                { Only c(true); visible(kOther, false); visible(kLanesAlt, false); }
                clearInst(kDraw); clearInst(kLanes);
                visible(kArea, true); visible(kDraw, true); visible(kLanes, true);
                visible(kStreet, true); visible(kDist, true); visible(kUnit, true);
                if (g_toHud) {   // the HUD in the iDrive navigation's layout: the street beside the bar, ~24 letters
                    Only h(false);
                    loadHudGeom();
                    visible(kIconA, false); visible(kIconB, false);   // its street picture would stay behind
                    std::vector<uint8_t> b; put16(b, kArea); put16(b, kArea); b.push_back((uint8_t)hudLayout());
                    send(0xC07, b);
                }
            }
            shown = true; drawn = -1000; lastBar = -1; barShown = false; drawnLanes = "\x01";
            shownStreet = shownDist = shownUnit = "\x01"; shownShield.clear();
        }
        if (want && shown) {
            const int big = n.type;                       // the current step, always (bar = its distance)
            const long long ang = n.hasAngle ? n.angle : -999;
            if (g_6wa) {
                if (big != drawn || ang != drawnAngle || n.exits != drawnExits) {
                    const unsigned nextBuf = (cur6waBuf == k6waDrawA) ? k6waDrawB : k6waDrawA;
                    printf("[cluster] 6WA arrow: type %d (%lld m, buf %02X)\n", big, n.dist, nextBuf);
                    g_inst = nextBuf; g_item = 0;
                    clearInst(nextBuf);
                    drawManeuver6wa(big, n.hasAngle, n.angle, n.exits);
                    swapInst(cur6waBuf, nextBuf);
                    clearInst(cur6waBuf);
                    cur6waBuf = nextBuf;
                    g_inst = kDraw;
                    drawn = big; drawnAngle = ang; drawnExits = n.exits;
                }
                std::string dist = n.distText;
                for (size_t i = 0; i < dist.size(); ++i) if (dist[i] == ',') dist[i] = '.';
                if (dist.size() > 4) dist = dist.substr(0, 4);
                std::string unit = unitText(n.unit);
                if (dist != shownDist) { text(k6waDist, dist); shownDist = dist; }
                if (unit != shownUnit) { text(k6waUnit, unit); shownUnit = unit; }
            } else {
                if (big != drawn || ang != drawnAngle || n.lanes != drawnLanes || n.exits != drawnExits
                    || n.exitNo != drawnExitNo) {
                    printf("[cluster] big arrow: type %d (%lld m), next: type %d '%s'\n", big, n.dist, n.type2,
                           n.road2.c_str());
                    std::vector<Lane> lanes = parseLanes(n.lanes);
                    g_dy = 0;                                 // lanes have their own strip
                    if (g_toCluster) { Only c(true); arrowPass(big, n, kColour, false); }
                    if (g_toHud) { Only h(false); arrowPass(big, n, (uint8_t)hudColour(), true); }
                    if (n.lanes != drawnLanes) {
                        if (!lanes.empty()) { printf("[cluster] lanes %s\n", n.lanes.c_str()); drawLanes(lanes); }
                        else clearInst(kLanes);
                    }
                    drawn = big; drawnAngle = ang; drawnLanes = n.lanes; drawnExits = n.exits; drawnExitNo = n.exitNo;
                }
                // top line: street and distance of the current step
                bool u16 = utf16Text(n.road);
                const size_t maxLen = streetLen();
                std::string road = shortenStreet(n.road, maxLen);
                std::string street = fitStreet(u16 ? road : toIso(road), u16, maxLen);
                std::string dist = n.distText;
                // the big distance font has no comma ("5,4" shows as "5 4"), the point works
                for (size_t i = 0; i < dist.size(); ++i) if (dist[i] == ',') dist[i] = '.';
                if (dist.size() > 5) dist = dist.substr(0, 5);
                std::string unit = unitText(n.unit);
                // road shield (A = blue, B = yellow) in both RoadIcon areas when the step's road carries a number
                std::string sh = roadShield(n.road);
                if (sh.empty()) sh = roadShield(n.road2);
                // speed limit sign goes into the same picture; Android Auto sends none, only the demo has one
                char key[32]; snprintf(key, sizeof(key), "%s|%d", sh.c_str(), n.speedLimit);
                if (key != shownShield) {
                    // the shield bitmap is sized for the cluster RoadIcon area; the HUD strip differs, so skip it there
                    Only c(true);
                    if (!sh.empty() || n.speedLimit > 0) {
                        std::vector<uint8_t> rle = rle32(topLine(sh, n.speedLimit));
                        printf("[cluster] top-line picture %s (%u bytes)\n", key, (unsigned)rle.size());
                        addBitmap(kIconA, rle); addBitmap(kIconB, rle);
                        visible(kIconA, true); visible(kIconB, true);
                    } else { visible(kIconA, false); visible(kIconB, false); }
                    shownShield = key;
                }
                if (!sh.empty()) {
                    const std::string bare = withoutShield(n.road, sh);
                    u16 = utf16Text(bare);
                    road = shortenStreet(bare, maxLen);
                    street = fitStreet(u16 ? road : toIso(road), u16, maxLen);
                }
                if (street != shownStreet) { text(kStreet, street, u16); shownStreet = street; }
                if (dist != shownDist) {
                    text(kDist, dist); shownDist = dist;
                    if (traceOn()) printf("[cluster] %lld ms: distance %s sent (nav.state seq %d)\n", nowMs(),
                                          dist.c_str(), n.seq);
                }
                if (unit != shownUnit) { text(kUnit, unit); shownUnit = unit; }
                // distance bar only from 1 km on, empty at the maneuver
                if (n.dist >= 0 && n.dist < kNear) {
                    const int v = (int)(n.dist * 255 / kNear);
                    if (lastBar < 0 || abs(v - lastBar) >= 4) { bar(v); lastBar = v; }
                    if (!barShown) { visible(kBar, true); barShown = true; }
                } else if (barShown) { visible(kBar, false); barShown = false; lastBar = -1; }
            }
        }
        if (!want && shown) {
            if (!bmw) {
                printf("[cluster] hide\n");
                hideNav();
            } else printf("[cluster] handing the cluster to the iDrive navigation\n");
            shown = false;
        }
        usleep(250000);
    }
    if (shown && !(nowMs() < g_bmwUntil)) { hideNav(); usleep(300000); }
    printf("[cluster] end\n");
    fflush(stdout);
    _exit(0);
}
