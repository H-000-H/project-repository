#include "app_thread.hh"
#include "app_wifi.hh"
namespace app 
{
    namespace wifi
    {
        void wifi_thread(void* param) 
        {
            static WifiRouter wifi_router
            (
                WifiRouter::Config
                {
                    .mode = WifiRouter::Mode::STA_AP,
                    .sta  = 
                    {
                    .ssid     = "upstream-ssid",
                    .password = "12345678",
                    },
                    .ap   = 
                    {
                    .ssid         = "wifi-rounter",
                    .password     = "12345678",
                    .max_link_num = 4,
                    },  
                }
            );
        
        }
    }
}


