#ifndef WIFI_CONTROL_INTERFACE_HH
#define WIFI_CONTROL_INTERFACE_HH
#include "page-manage.hh"
#include "page-layout.hh"
namespace ui
{
class WifiControlInterfacePage
{
public:
    WifiControlInterfacePage();
    ~WifiControlInterfacePage();

private:
    PageManage page_;
    PageLayout layout_;
};
}
#endif
