/* SPDX-License-Identifier: GPL-3.0-only */

/* the phone's last SPS and PPS, kept also while its pictures are dropped: sent once per session, they are needed
 * again when a camera hands our stream back and a later key frame sets it up (side_camera) */
#include <string.h>

enum { SET_MAX = 512 };

static uint8_t g_sps[SET_MAX], g_pps[SET_MAX];
static size_t g_sps_len, g_pps_len;

/* a NAL unit with its start code, of type 7 (SPS) or 8 (PPS); a larger one is not kept */
static void param_sets_note(const uint8_t* nal, size_t len, int type)
{
    if (len > SET_MAX || (type != 7 && type != 8))
        return;
    memcpy(type == 7 ? g_sps : g_pps, nal, len);
    *(type == 7 ? &g_sps_len : &g_pps_len) = len;
}

/* both kept, one after the other, into out (at least 2 * SET_MAX bytes and FFmpeg's padding); 0: none kept */
static size_t param_sets_copy(uint8_t* out)
{
    if (!g_sps_len || !g_pps_len)
        return 0;
    memcpy(out, g_sps, g_sps_len);
    memcpy(out + g_sps_len, g_pps, g_pps_len);
    memset(out + g_sps_len + g_pps_len, 0, AV_INPUT_BUFFER_PADDING_SIZE);
    return g_sps_len + g_pps_len;
}

/* another phone's session sends its own */
static void param_sets_forget(void)
{
    g_sps_len = g_pps_len = 0;
}
