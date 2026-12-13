// the parking screen left by the driver while the parking sensors stay on (README.md, Parking assistant)
#include "apps/hmi-plugin/cds.hpp"
#include "apps/hmi-plugin/ids.hpp"
#include "apps/hmi-plugin/log.hpp"
#include "apps/hmi-plugin/oe.hpp"
#include "core/contract/ram3_car.h"
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
namespace hmi_plugin {
namespace {
int g_gear=-1;                // driving.gear's number, 2 = reverse
long long g_pdcOnMs=0;        // when PDCStatus last became 1
volatile bool g_reopen=false; // the parking screen to be opened again (TargetPoll, HMI thread)
long long g_reopenMs=-100000;
}
void pdcDismissed(bool on){
    if(on){const int fd=open(RAM3_PDC_DISMISSED,O_WRONLY|O_CREAT|O_TRUNC,0644);if(fd>=0)close(fd);}
    else unlink(RAM3_PDC_DISMISSED);
}
bool pdcIsDismissed(){return access(RAM3_PDC_DISMISSED,F_OK)==0;}
void pdcOn(){g_pdcOnMs=now_ms();}
void pdcReset(){pdcDismissed(false);}
// PDCStatus stays 1 while the sensors stay on, also after BACK took the parking screen off: our page's focus then,
// not in reverse and not right after the PDC came on, means the parking screen is gone
bool pdcScreenLeft(){
    // BACK in reverse: the camera first, the parking screen is opened again
    if(g_pdcActive&&g_gear==2){g_reopen=true;plog("our page in reverse: the parking screen again",0);return false;}
    if(!g_pdcActive||g_gear==2||now_ms()-g_pdcOnMs<1500)return false;
    g_pdcActive=false;g_pdcFromAa=false;
    pdcDismissed(true);
    plog("parking screen left with the PDC still on (our page has the focus): picture shown",0);
    return true;
}
// the gear's text ('{"gear":2}'); reverse after the parking screen was left: hidden at once, iDrive brings the camera
void pdcGear(const char* text){
    const char* d=text;while(*d&&(*d<'0'||*d>'9'))++d;
    const int g=*d?atoi(d):-1;
    if(g>=0)g_gear=g;
    if(g==2&&pdcIsDismissed()){
        pdcDismissed(false);g_pdcActive=true;touch(kHidden);g_reopen=true;
        plog("reverse with the PDC still on: picture hidden, the parking screen again",0);
    }
}
// iDrive opens the parking screen only when the PDC comes on: with the sensors still on after BACK it stays away in
// reverse, so it is opened as iDrive's own controller does (activateMacroApplication(10, true)), at most every 2 s
void pdcReopenTick(){
    if(!g_reopen)return;
    g_reopen=false;
    const long long now=now_ms();
    if(g_gear!=2||now-g_reopenMs<2000||!g_oeAppMgrHooked||!g_oeAppMgrObj||!g_oeOrigActivateMacroApp)return;
    const int cur=g_oeOrigGetActiveApp?((int(*)(void*))g_oeOrigGetActiveApp)((void*)g_oeAppMgrObj):-1;
    if(cur==10){plog("parking screen already in front",0);return;}
    g_reopenMs=now;
    plog("reverse: parking screen opened again, app was",cur);
    oeHookActivateMacroApplication((void*)g_oeAppMgrObj,10,true);   // the hook notes the picture to return to
}
}
