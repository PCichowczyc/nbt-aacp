/* SPDX-License-Identifier: GPL-3.0-only */

/* our stream handed back before a side camera needs the window server for itself, and set up again on the next key
 * frame: on the side camera's opening, or before it, once our page was left (docs/DECODER.md, Side cameras) */
#include <unistd.h>
#include "apps/decoder/base.h"
#include "apps/decoder/car.h"
#include "apps/decoder/decode.h"
#include "apps/decoder/hw.h"
#include "apps/decoder/notice_ui.h"
#include "apps/decoder/window.h"
#include "core/contract/ram3_car.h"

enum { IDLE_MS = 1500 };   /* our page left and no camera on for this long: the camera's own stream is gone too */
/* a side camera over another one: the first one's stream ends within 0.1 s, the side camera's starts after 1 s */
enum { GAP_FROM_MS = 400, GAP_TO_MS = 550 };

static int g_hold;         /* no stream of ours: the phone's pictures are dropped */
static int g_side;         /* a side camera is on */
static long long g_over_at; /* it came over a camera that was on, since when; 0: it did not */
static long long g_idle_from;

int camera_side(void) { return g_hold || g_side; }

/* our page is not on screen, no camera is on and nothing else of ours needs the stream (the notice over iDrive, or
 * pictures decoded in the background), for IDLE_MS */
static int page_left(long long now)
{
    if (g_side || camera_live() || notice_started() || access(RAM3_HIDDEN, F_OK) != 0 ||
        access("decoder.bgvideo", F_OK) == 0) {
        g_idle_from = 0;
        return 0;
    }
    if (!g_idle_from)
        g_idle_from = now;
    return now - g_idle_from >= IDLE_MS;
}

static void hand_back(const char* why)
{
    g_hold = 1;
    if (!g_car.ready)
        return;
    const int ui = ui_lock();
    hw_stream_drop();
    ui_unlock(ui);
    decoder_reset();
    decoder_say("camera: stream handed back (%s), the phone's pictures dropped", why);
}

void camera_side_session_end(void)
{
    if (!g_hold && !g_side && !notice_started() && !camera_live())
        hand_back("session ended");
}

/* may the stream go now that a side camera is on: at once, or in the gap between the two cameras' streams */
static int side_gap(long long now)
{
    if (!g_over_at)
        return 1;
    const long long since = now - g_over_at;
    return since >= GAP_FROM_MS && since <= GAP_TO_MS && !camera_reverse();
}

void camera_side_policy(void)
{
    const long long now = decoder_now_ms();
    const int side = access(RAM3_CAMERA, F_OK) == 0;
    if (side && !g_side && !g_hold && g_car.ready && camera_live()) {
        g_over_at = now;
        decoder_say("camera: side camera over another camera, the stream goes between the two");
    }
    g_side = side;
    if (!side)
        g_over_at = 0;
    const int left = page_left(now);
    if (!g_hold && ((side && side_gap(now)) || left))
        hand_back(side ? "side camera on" : "our page left");
    else if (g_hold && !side && access(RAM3_HIDDEN, F_OK) != 0) {
        g_hold = 0;
        decoder_say("camera: our page is back, the stream comes back with the next key frame");
    }
}
