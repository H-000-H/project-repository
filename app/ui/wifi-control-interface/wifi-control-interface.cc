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
        theme->style_nav_bar(top_bar);
        lv_obj_t* title = lv_label_create(top_bar);
        lv_label_set_text(title, "WiFi");
        lv_obj_add_style(title, &theme->style_title(), 0);

        lv_obj_t* content = layout_.content_slot();

        lv_obj_t* card = lv_obj_create(content);/*圆形脚卡片*/
        lv_obj_set_width(card, LV_PCT(100));
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);/*垂直布局*/

        lv_obj_t* row = lv_obj_create(card);/*行*/
        theme->style_list_row(row, /*with_divider=*/false);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);

        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, "WLAN");
        lv_obj_set_flex_grow(lbl, 1);

        lv_obj_t* sw = lv_switch_create(row); 
        lv_obj_add_state(sw, LV_STATE_CHECKED);

        lv_obj_t* footer = layout_.footer_slot();
        lv_obj_t* scan_btn = lv_button_create(footer);
        theme->style_button_tinted(scan_btn);

        lv_obj_t* btn_lbl = lv_label_create(scan_btn);
        lv_label_set_text(btn_lbl, "Scan");
    }

    PageLayout& WifiControlInterfacePage::layout() noexcept { return layout_; }

    PageManage& WifiControlInterfacePage::page() noexcept { return page_; }
    WifiControlInterfacePage::~WifiControlInterfacePage() = default;
}