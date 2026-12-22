/* the switch of an Android phone from normal to accessory mode; it then reappears as 18d1:2d00/2d01 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "apps/supervisor/accessory_switch.h"
#include "plugins/android-auto/launch/android_usb.h"
#include "core/supervisor/child.h"
#include "core/supervisor/journal.h"
#include "core/supervisor/phone_usb.h"
#include "core/supervisor/runtime.h"
#include "core/supervisor/stop.h"

/* switches the found phone and waits for the end of the tool, which logs the answer */
void run_accessory_switch(Service* s)
{
    Child sw;
    char* args[] = {"./oneplus_native", "--switch-aa", s->bus_text, s->device_text, 0};
    char id[16];
    snprintf(id, sizeof(id), "%04x:%04x", found_v, found_p);
    setenv("NBT_PHONE_ID", id, 1);
    snprintf(s->bus_text, sizeof(s->bus_text), "%d", s->bus);
    snprintf(s->device_text, sizeof(s->device_text), "%d", s->device);
    sw = child_spawn(args, 0, "switch.log");
    while (!stopping && child_alive(&sw))
        usleep(100000);
    child_end(&sw);
}

/* at boot, while iDrive starts: a wireless adapter that gets no answer for 12 s leaves USB and later drops the first
 * session (seen: BLOW CarConnect). With the file "early-switch" it is answered at once, 3 times at most */
void switch_early(Service* s)
{
    static int tries;
    if (tries >= 3 || access(EARLY_SWITCH_FILE, F_OK) || s->gate || access(GATE_FILE, F_OK) == 0)
        return;
    if (find_phone(&s->bus, &s->device) != PHONE_NORMAL)
        return;
    ++tries;
    run_accessory_switch(s);
    journal_add("early switch %d bus=%d dev=%d answered=%d", tries, s->bus, s->device,
                android_log_has("switch.log", "AOA_PROTOCOL_OK"));
}
