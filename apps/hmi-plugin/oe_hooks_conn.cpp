// the takeover's hooks: the row's checkmark on audio source changes, and the macro apps' close
#include "apps/hmi-plugin/oe.hpp"
#include "apps/hmi-plugin/cds.hpp"
#include "apps/hmi-plugin/entry.hpp"
#include "apps/hmi-plugin/log.hpp"
#include "core/contract/ram3_car.h"
#include <unistd.h>
#include <pthread.h>
#include <stdio.h>
namespace hmi_plugin {
namespace {
int g_oeMacroSavedHold=0;
}
// syncs the Multimedia row's checkmark on HmiMain3D's own thread when CDevConnectionMaster reports an audio source
// change (README.md, Checkmark of the Multimedia row)
static void oeHookOnConnSync(void* selfSel,const char* why){
    g_oeSrcChangeMs=now_ms();
    if(!selfSel||!g_oeModelQ||g_oeCmdId<0||!g_oeGetAudioCmdFn)return;
    const int audioCmd=((int(*)(void*))g_oeGetAudioCmdFn)(selfSel);
    bool isMM=false;
    if(g_oeSelCtxOff>=0&&g_oeGetAudioDevFn&&g_oeGetActiveSrcFn&&g_oeIsMmSrcFn){
        void* const dev=((void*(*)(unsigned long))g_oeGetAudioDevFn)
                        ((unsigned long)selfSel+(unsigned long)g_oeSelCtxOff);
        if(dev){
            const int src=((int(*)(void*,int))g_oeGetActiveSrcFn)(dev,0);
            isMM=(((unsigned char(*)(void*,int))g_oeIsMmSrcFn)(dev,src)!=0);
        }
    } else {
        isMM=(audioCmd==g_oeCmdId)?Entry::onAaSource():(audioCmd>0);
    }
    const unsigned long qVt=*(volatile unsigned int*)g_oeModelQ;
    typedef void (*SetSelFn)(unsigned long,int,bool);
    const SetSelFn setSel=*(const SetSelFn*)(qVt+0x54);
    if(isMM&&audioCmd>0){
        const int targetIdx=((int(*)(unsigned long,int))(*(unsigned int*)(qVt+0x20)))(g_oeModelQ,audioCmd);
        if(targetIdx>=0){
            const int rows=((int(*)(unsigned long))(*(unsigned int*)(qVt+0x40)))(g_oeModelQ);
            for(int r=0;r<rows&&r<64;++r){
                const int cmd=((int(*)(unsigned long,int))(*(unsigned int*)(qVt+0x1c)))(g_oeModelQ,r);
                if(cmd==100||cmd==101)continue;   // skip Sound / Tone (matches updateSelectionMark)
                setSel(g_oeModelQ,r,r==targetIdx);
            }
        }
    } else if(audioCmd==g_oeCmdId){
        const int oeIdx=((int(*)(unsigned long,int))(*(unsigned int*)(qVt+0x20)))(g_oeModelQ,g_oeCmdId);
        if(oeIdx>=0) setSel(g_oeModelQ,oeIdx,false);
    }
    char msg[128];
    snprintf(msg,sizeof msg,"oe checkmark (%s): isMM=%d audioCmd=%d",why,isMM?1:0,audioCmd);
    plog(msg,0);
}
void oeHookOnConn0(void* selfSel){
    if(g_oeOrigOnConn0) ((void(*)(void*))g_oeOrigOnConn0)(selfSel);
    oeHookOnConnSync(selfSel,"conn");
}
void oeHookOnConn0Thunk(void* selfConn){
    oeHookOnConn0((char*)selfConn-g_oeSelConnOff);
}
void oeHookOnConn1(void* selfSel){
    if(g_oeOrigOnConn1) ((void(*)(void*))g_oeOrigOnConn1)(selfSel);
    oeHookOnConnSync(selfSel,"disc");
}
void oeHookOnConn1Thunk(void* selfConn){
    oeHookOnConn1((char*)selfConn-g_oeSelConnOff);
}

static void* g_appMgr=0;   // CHmiApplicationManager, from the hook's first call
// iDrive's active app, or -1: iDrive closes a macro app only when it is that one
int oeActiveApp(){
    return g_appMgr&&g_oeOrigGetActiveApp?((int(*)(void*))g_oeOrigGetActiveApp)(g_appMgr):-1;
}
// the side cameras (11) and night vision (12) change neither gear nor PDC: the decoder stops the picture on this
// file, else the unit resets when the camera closes (docs/DECODER.md)
static void macroCamera(int macroApp,bool open){
    if(macroApp==11||macroApp==12){if(open){touch(RAM3_CAMERA);pdcSideCamera();}else unlink(RAM3_CAMERA);}
    if(open&&macroApp==11&&entry.holdFocused())sideOpened(oeActiveApp());else sideClosed();
}
// the side camera's button pressed again after it closed, with our page back: iDrive still counts app 11 as active
// and closes it once more, which its own side turns into MEDIA and leaves our page
static bool sideCloseTwice(int macroApp){
    if(macroApp!=11||access(RAM3_CAMERA,F_OK)==0||!entry.holdFocused())return false;
    plog("oe hook: side camera closed again with our page on screen, ignored",0);
    return true;
}
// replacement for CHmiApplicationManager::activateMacroApplication(int macroApp, bool open) (slot 6): closing PDC,
// SideView or NightVision returns to our hold page if it was on screen (README.md, Parking and other macro apps)
void oeHookActivateMacroApplication(void* self,int macroApp,bool open){
    g_appMgr=self;const int curApp=oeActiveApp();
    const bool inMacro=(curApp==10||curApp==11||curApp==12);
    if(open){const bool overPage=sideOverPage(curApp);macroCamera(macroApp,true);
        if(!inMacro){
            g_oeMacroSavedHold=entry.holdFocused()||overPage?1:0;
            char msg[160];
            snprintf(msg,sizeof msg,"oe hook: activateMacroApplication(app=%d, open=1) curApp=%d holdFocused=%d",
                     macroApp,curApp,g_oeMacroSavedHold);
            plog(msg,0);
        }
        if(g_oeOrigActivateMacroApp)
            ((void(*)(void*,int,bool))g_oeOrigActivateMacroApp)(self,macroApp,open);
        return;
    }
    if(sideCloseTwice(macroApp))return;
    const bool returnToHold=(g_oeMacroSavedHold!=0);g_oeMacroSavedHold=0;
    {
        char msg[160];
        snprintf(msg,sizeof msg,"oe hook: activateMacroApplication(app=%d, open=0) curApp=%d savedHold=%d",
                 macroApp,curApp,returnToHold?1:0);
        plog(msg,0);
    }
    // iDrive's own close always runs: skipped, iDrive still counts the parking screen as open (README.md, Parking
    // and other macro apps)
    if(g_oeOrigActivateMacroApp)
        ((void(*)(void*,int,bool))g_oeOrigActivateMacroApp)(self,macroApp,open);
    macroCamera(macroApp,false);if(returnToHold){
        pthread_mutex_lock(&g_oeMu);
        oeEnsureDeferredLocked();
        const unsigned long holdId=g_oeHoldHmiId;
        const unsigned long svcObj=g_oeSvcObj;
        const long ctxOff=g_oeSvcCtxOff;
        pthread_mutex_unlock(&g_oeMu);
        if(holdId&&svcObj&&ctxOff>=0){
            if(!pdcKeepHidden())g_pdcActive=g_pdcFromAa=false;
            g_pdcBack=false;
            g_pdcReturnUntil=0;
            const unsigned long ctx=svcObj+(unsigned long)ctxOff;
            const unsigned long ctxVt=*(unsigned int*)ctx;
            void* const sm=((void*(*)(unsigned long,int))(*(unsigned int*)(ctxVt+16)))(ctx,10);
            if(sm){
                const unsigned long smVt=*(unsigned int*)sm;
                ((void(*)(void*,unsigned long))(*(unsigned int*)(smVt+52)))(sm,holdId);
                plog("oe hook: PDC closed by iDrive -> switched to hold HmiId",(int)holdId);
            }
        }
    }
}
}
