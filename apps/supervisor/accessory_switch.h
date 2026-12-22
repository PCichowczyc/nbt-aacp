/* the switch of an Android phone from normal to accessory mode */
#ifndef NBT_SUPERVISOR_ACCESSORY_SWITCH_H
#define NBT_SUPERVISOR_ACCESSORY_SWITCH_H

#include "core/supervisor/service.h"

void run_accessory_switch(Service* s);
void switch_early(Service* s);

#endif
