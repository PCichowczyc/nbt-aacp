/* SPDX-License-Identifier: GPL-3.0-only */

/* the side cameras: iDrive's frame watchdog for their picture fails while our stream is in the window server, so the
 * stream is handed back while they are on and set up again on the next key frame (docs/DECODER.md, Side cameras) */
#include <unistd.h>
#include "apps/decoder/base.h"
#include "apps/decoder/car.h"
#include "apps/decoder/decode.h"
#include "apps/decoder/hw.h"
#include "apps/decoder/notice_ui.h"
#include "apps/decoder/window.h"
#include "core/contract/ram3_car.h"

static int g_side, g_handed_back;

int camera_side(void) { return g_side; }

void camera_side_policy(void)
{
    g_side = access(RAM3_CAMERA, F_OK) == 0;
    if (g_side && !g_handed_back) {
        g_handed_back = 1;
        if (!g_car.ready) {
            decoder_say("camera: side camera on, no stream to hand back");
            return;
        }
        const int ui = ui_lock();
        hw_stream_drop();
        ui_unlock(ui);
        decoder_reset();
        decoder_say("camera: side camera on, stream handed back, the phone's pictures dropped");
    } else if (!g_side && g_handed_back) {
        g_handed_back = 0;
        decoder_say("camera: side camera off, the stream comes back with the next key frame");
    }
}
