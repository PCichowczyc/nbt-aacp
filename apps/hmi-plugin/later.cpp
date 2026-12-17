// delayed runnables on the monotonic clock: BMW's post(runnable, ms) counts on the wall clock (README.md, Delays)
#include "apps/hmi-plugin/nbt_image_abi.hpp"
#include <pthread.h>
#include <time.h>
#include "apps/hmi-plugin/plugin_app_abi.hpp"
#include "apps/hmi-plugin/later.hpp"
#include "apps/hmi-plugin/log.hpp"
namespace hmi_plugin {
namespace {
struct Item { bmw::PluginApp* app; bmw::Runnable* what; long long due; };
const int kItems=32;
Item g_items[kItems];
int g_count=0;
bool g_on=false;
pthread_t g_thread;
pthread_mutex_t g_mu=PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t g_wake;
// the item due first, -1: none
int firstDue() {
    int best=-1;
    for(int i=0;i<g_count;++i)if(best<0||g_items[i].due<g_items[best].due)best=i;
    return best;
}
void waitUntil(long long due) {
    struct timespec t;
    t.tv_sec=(time_t)(due/1000);t.tv_nsec=(long)(due%1000)*1000000;
    pthread_cond_timedwait(&g_wake,&g_mu,&t);
}
void* laterThread(void*) {
    pthread_mutex_lock(&g_mu);
    while(g_on){
        const int i=firstDue();
        if(i<0){pthread_cond_wait(&g_wake,&g_mu);continue;}
        if(g_items[i].due>now_ms()){waitUntil(g_items[i].due);continue;}
        const Item it=g_items[i];
        g_items[i]=g_items[--g_count];
        it.app->post(it.what,0);   // under the lock: none after laterStop()
    }
    pthread_mutex_unlock(&g_mu);
    return 0;
}
}
void laterStart() {
    pthread_condattr_t ca;
    pthread_condattr_init(&ca);pthread_condattr_setclock(&ca,CLOCK_MONOTONIC);
    pthread_cond_init(&g_wake,&ca);pthread_condattr_destroy(&ca);
    g_count=0;g_on=true;
    if(pthread_create(&g_thread,0,laterThread,0)!=0){g_on=false;plog("delays: no thread, on iDrive's clock",0);}
}
void laterStop() {
    pthread_mutex_lock(&g_mu);
    const bool was=g_on;
    g_on=false;g_count=0;
    if(was)pthread_cond_signal(&g_wake);
    pthread_mutex_unlock(&g_mu);
    if(was){pthread_join(g_thread,0);pthread_cond_destroy(&g_wake);}
}
void postLater(bmw::PluginApp* app,bmw::Runnable* what,unsigned ms) {
    pthread_mutex_lock(&g_mu);
    const bool mine=g_on&&ms>0&&g_count<kItems;
    if(mine){
        g_items[g_count].app=app;g_items[g_count].what=what;g_items[g_count].due=now_ms()+ms;
        ++g_count;
        pthread_cond_signal(&g_wake);
    }
    pthread_mutex_unlock(&g_mu);
    if(!mine)app->post(what,ms);
}
}
