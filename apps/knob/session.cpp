// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0

// nbt_knob: the phone session's state, as native_service and the phone report it

#include "core/knob/knob.hpp"
#include "core/knob/session.hpp"
#include "core/base/clock.h"
#include <pthread.h>
#define printf stamped

namespace knob {
// the Android Auto picture is on screen and a phone session runs (NAV's audio action)
bool aaActive() { return access(RAM3_HIDDEN, F_OK) != 0 && sessionRunning(); }

// the state file read at most every 20 ms: dozens of callers opened it on every pass (valinet ghreyy59 101dcaf)
static bool stateHas(const char* what) {
    static pthread_mutex_t mx = PTHREAD_MUTEX_INITIALIZER;
    static char buf[160];
    static bool have = false;
    static long long readAt = 0;
    pthread_mutex_lock(&mx);
    const long long now = clock_ms();
    if (now - readAt >= 20 || now < readAt) {
        readAt = now;
        FILE* f = fopen(RAM3_STATE, "r");
        have = f != 0;
        if (f) { const size_t n = fread(buf, 1, sizeof(buf) - 1, f); fclose(f); buf[n] = 0; }
    }
    const bool r = have && strstr(buf, what) != 0;
    pthread_mutex_unlock(&mx);
    return r;
}

bool sessionRunning() { return stateHas("state=running"); }

// the session is CarPlay's (native_service's kind= line)
bool carPlaySession() { return stateHas("kind=carplay"); }

int mediaState() {   // 2 = playing, 3 = paused, 0 = unknown
    FILE* f = fopen(RAM3_MEDIA, "r");
    if (!f) return 0;
    int st = 0;
    if (fscanf(f, "%d", &st) != 1) st = 0;
    fclose(f);
    return st;
}
}  // namespace knob
