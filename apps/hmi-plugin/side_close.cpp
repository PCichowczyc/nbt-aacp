// the side cameras' button closes them also when they were opened from our page (README.md, Side cameras from our page)
#include "apps/hmi-plugin/ids.hpp"
#include "apps/hmi-plugin/log.hpp"
#include "apps/hmi-plugin/oe.hpp"
#include <string.h>
#include <unistd.h>
namespace hmi_plugin {
namespace {
int g_sideFrom=-1;   // iDrive's active app when a camera screen opened over our page, -1: none did
int g_sideApp=0;     // that screen's macro app, the last one if one opened over the other
// CMacroKeysController::onSideViewStatus after its question: add $0x10,%esp; cmp $0xb,%eax; jne "already closed"
const unsigned char kAsksClose[]={0x83,0xc4,0x10,0x83,0xf8,0x0b,0x0f,0x85,0x0c,0x01,0x00,0x00};
}
void sideClosed(){g_sideFrom=-1;}
bool sideOverPage(int activeApp){return g_sideFrom>=0&&activeApp==g_sideFrom&&access(kLeave,F_OK)!=0;}
bool sideOpened(int macroApp,int activeApp,bool focused){
    const bool overPage=focused||sideOverPage(activeApp);
    g_sideApp=macroApp;g_sideFrom=overPage?activeApp:-1;
    return overPage;
}
// CHmiApplicationManager::getActiveApplication (slot 3): 11 to the check before the side cameras' close, while its
// app is still the one they opened over and no key left them (README.md)
int oeHookGetActiveApp(void* self){
    const int app=((int(*)(void*))g_oeOrigGetActiveApp)(self);
    if(g_sideApp!=11||!sideOverPage(app))return app;
    if(memcmp(__builtin_return_address(0),kAsksClose,sizeof kAsksClose)!=0)return app;
    plog("side cameras opened from our page: iDrive closes them, its active app was",app);
    return 11;
}
}
