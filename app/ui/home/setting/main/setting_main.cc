/**
 * @file setting_main.cc
 * @author H-000-H
 * @brief 设置页实现
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "setting_main.hh"
#include "lvgl.h"
#include "system_log.h"
#include "ui_app.hh"
#include "../base/setting_base.hh"
#include <lvgl/core/lv_group.h>
namespace ui
{
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 本页日志标签
constexpr const char* const kTag = "setting_main";

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
SettingMain::SettingMain(App& app, lv_obj_t* parent) : app_(app)
{
    this->root_ = setting_base::create_page(parent);
    if(this->root_ == nullptr)
    {
        MT_LOG_ERROR(kTag, "create_page failed");
        return;
    }
    this->create_scroll();
    this->create_option_blue();
    this->create_option_net();
    this->create_option_power();
    /* 返回键只挂一次: bind_back_key 是无条件 add_event_cb,
       页面重建时旧控件已随页面删掉, 不会重复挂 */
    this->app_.bind_back_key(this->option_blue_);

    this->grab_focus();
}

void SettingMain::grab_focus()
{
    lv_group_t* group = this->app_.get_group();
    if((group == nullptr) || (this->option_blue_ == nullptr))
    {
        return; /* 指针后端(PC)没有焦点组, 正常 */
    }
    /* keypad 只把键发给组内聚焦的那个对象, 不进组等于按什么键都没反应 */
    lv_group_add_obj(group, this->option_blue_);
    lv_group_focus_obj(this->option_blue_);
}

bool SettingMain::create_scroll()
{
    if(this->scroll_ != nullptr)
    {
        MT_LOG_ERROR(kTag, "create_scroll: scroll has been created");
        return true;
    }
    this->scroll_ = setting_base::create_scroll(this->root_);
    if(this->scroll_ == nullptr)
    {
        MT_LOG_ERROR(kTag, "create_scroll failed");
        return false;
    }
    return true;
}

bool SettingMain::create_option_blue()
{
    if(this->scroll_ == nullptr)
    {
        return false;
    }
    return setting_base::create_option(this->scroll_, "blue or other link", LV_PCT(90), LV_PCT(15),
                                       &this->option_blue_, &this->option_blue_text_);
}

bool SettingMain::create_option_net()
{
    if(this->scroll_ == nullptr)
    {
        return false;
    }
    return setting_base::create_option(this->scroll_, "net", LV_PCT(90), LV_PCT(15),
                                       &this->option_net_, &this->option_net_text_);
}

bool SettingMain::create_option_power()
{
    if(this->scroll_ == nullptr)
    {
        return false;
    }
    return setting_base::create_option(this->scroll_, "power", LV_PCT(90), LV_PCT(15),
                                       &this->option_power_, &this->option_power_text_);
}
} // namespace ui
