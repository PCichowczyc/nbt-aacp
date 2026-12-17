// delayed runnables that a change of the car's clock does not stop (later.cpp)
#ifndef HMI_PLUGIN_LATER_HPP
#define HMI_PLUGIN_LATER_HPP
#include "apps/hmi-plugin/hidden.hpp"
#include "apps/hmi-plugin/plugin_app_abi.hpp"
namespace hmi_plugin {
AA_HIDDEN void laterStart();
AA_HIDDEN void laterStop();   // before the app stops: nothing is posted to it any more
AA_HIDDEN void postLater(bmw::PluginApp* app,bmw::Runnable* what,unsigned ms);
}
#endif
