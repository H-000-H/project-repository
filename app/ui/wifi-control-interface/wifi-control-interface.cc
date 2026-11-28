#include "wifi-control-interface.hh"
#include "include/lvgl/lv_types.h"
#include "ui-theme.hh"
namespace ui 
{
    WifiControlInterfacePage::WifiControlInterfacePage():
    page_(*this,nullptr,false),layout_(Region::TopBar | Region::Content | Region::Footer,
                  page_.get_page(),
                  ui::PageLayout::LayoutMode::LeftNavTopTabs)
    {
        auto theme = Theme::get();
        if(!theme || !page_.is_valid() || !layout_.is_built())
            return;
        theme->style_page_container(page_.get_page());
        lv_obj_t * top_bar = layout_.top_bar_slot();
        theme->style_nav_bar(top_bar);
    }
    WifiControlInterfacePage::~WifiControlInterfacePage() = default;
}