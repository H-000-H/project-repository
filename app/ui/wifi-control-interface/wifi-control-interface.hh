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

    // 本页句柄 (供 router 入栈/查找)
    PageManage& page() noexcept ;
    PageLayout& layout() noexcept ;
private:
    PageManage page_;
    PageLayout layout_;
};
}
#endif
