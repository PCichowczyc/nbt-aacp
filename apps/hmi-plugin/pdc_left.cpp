// the parking screen left by the driver while the parking sensors stay on (README.md, Parking assistant)
#include "apps/hmi-plugin/cds.hpp"
#include "apps/hmi-plugin/ids.hpp"
#include "apps/hmi-plugin/log.hpp"
#include "core/contract/ram3_car.h"
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
namespace hmi_plugin {
namespace {
int g_gear=-1;                // driving.gear's number, 2 = reverse
long long g_pdcOnMs=0;        // when PDCStatus last became 1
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
    if(!g_pdcActive||g_gear==2||now_ms()-g_pdcOnMs<1500)return false;
    g_pdcActive=false;g_pdcFromAa=false;
    pdcDismissed(true);
    plog("parking screen left with the PDC still on (our page has the focus): picture shown",0);
    return true;
}
// the side camera's button again takes it off without a close of its macro app: our page's focus means it is gone
void cameraScreenLeft(){
    if(unlink(RAM3_CAMERA)==0)plog("side camera screen left (our page has the focus): picture shown",0);
}
// the gear's text ('{"gear":2}'); reverse after the parking screen was left: hidden at once, iDrive brings the camera
void pdcGear(const char* text){
    const char* d=text;while(*d&&(*d<'0'||*d>'9'))++d;
    const int g=*d?atoi(d):-1;
    if(g>=0)g_gear=g;
    if(g==2&&pdcIsDismissed()){
        pdcDismissed(false);g_pdcActive=true;touch(kHidden);
        plog("reverse with the PDC still on: picture hidden again",0);
    }
}
}
