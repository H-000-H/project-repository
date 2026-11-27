/**
 * @file ui_app.cc
 * @author H-000-H
 * @brief UI 组合根实现: 输入设备装配 + 外壳/主窗口创建 + 单页面的排队切换
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "ui_app.hh"
#include "input_backend.hh"
#include "system_log.h"
#include <cstring>
#include <lvgl/core/lv_group.h>
#include <lvgl/core/lv_obj_style.h>

namespace ui
{
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
constexpr const char* const kTag = "ui_app";
// 页面名 (ui_task / 桌面图标 / 锁屏跳转都用这两个字符串)
constexpr const char* const kLockName = "lock";
constexpr const char* const kSettingName = "setting";

namespace
{
// 名字比对: 空指针当不匹配
bool name_is(const char* name, const char* target)
{
    return (name != nullptr) && (std::strcmp(name, target) == 0);
}

// 页面容器只当挂载点: 去掉主题默认卡片样式(底色/圆角/内边距), 桌面壁纸透出来
void strip_page_style(lv_obj_t* obj)
{
    lv_obj_remove_style_all(obj); /* 会连本地宽高一起清掉, 下面补回来 */
    lv_obj_set_size(obj, LV_PCT(100), LV_PCT(100));
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE); /* 透传点击: 别挡住桌面图标 */
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}
} // namespace

bool App::init(lv_display_t* disp, InputBackend& input)
{
    if(disp == nullptr)
    {
        MT_LOG_ERROR(kTag, "init: disp 为空, 拒绝 (不用默认屏兜底)");
        return false;
    }
    this->disp_ = disp;

    if(!this->set_input(input))
    {
        return false;
    }
    if(!this->desktop_.create(disp))
    {
        MT_LOG_ERROR(kTag, "desktop create failed");
        return false;
    }
    /* 桌面图标点击要跳页: Desktop 是 App 的成员, 构造期拿不到 App, 这里事后注入 */
    this->desktop_.bind_router(*this);

    /* 全局根挂在桌面场景根下: 页面才盖在图标之上; 静态存储, 不走堆 */
    this->window_ = MainWindow::create(this->desktop_.get_screen());
    if((this->window_ == nullptr) || (this->window_->root() == nullptr))
    {
        MT_LOG_ERROR(kTag, "main window create failed");
        return false;
    }
    strip_page_style(this->window_->root());

    if(!this->top_bar_.create(disp))
    {
        MT_LOG_ERROR(kTag, "top bar create failed");
        return false;
    }
    return true;
}

bool App::set_input(InputBackend& input)
{
    if(this->disp_ == nullptr)
    {
        MT_LOG_ERROR(kTag, "set_input: disp 还没设, 先 init");
        return false;
    }
    if(this->input_ == &input)
    {
        return input.attach(this->disp_); /* 同一个后端重复调: attach 自己幂等 */
    }
    if(this->input_ != nullptr)
    {
        this->input_->detach(); /* 旧的先摘干净: 两个 indev 同时活在一块屏上会互相打架 */
    }

    this->input_ = &input;
    if(!input.attach(this->disp_))
    {
        this->input_ = nullptr;
        MT_LOG_ERROR(kTag, "input attach failed");
        return false;
    }
    return true;
}

lv_group_t* App::get_group() const
{
    return (this->input_ != nullptr) ? this->input_->group() : nullptr;
}

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 换页请求: 只排队

bool App::show_page(const char* name)
{
    if(name_is(name, kLockName))
    {
        return this->queue(RouteOp::LOCK);
    }
    if(name_is(name, kSettingName))
    {
        return this->queue(RouteOp::SETTING);
    }
    MT_LOG_ERROR(kTag, "show_page: \"%s\" 不认识", (name != nullptr) ? name : "(null)");
    return false;
}

bool App::back()
{
    if(this->current_ == RouteOp::NONE)
    {
        return false; /* 本来就没页面, 回无可回 */
    }
    return this->queue(RouteOp::BACK);
}

bool App::reset_to(const char* name)
{
    return this->show_page(name);
}

bool App::queue(RouteOp op)
{
    if(this->pending_ != RouteOp::NONE)
    {
        MT_LOG_WARN(kTag, "route override: 待执行的请求被顶掉 (old=%u, new=%u)",
                    static_cast<unsigned>(this->pending_), static_cast<unsigned>(op));
    }
    this->pending_ = op;
    return true;
}

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 每帧驱动

void App::tick()
{
    /* 执行攒下的换页请求: 它们来自上一帧的事件/定时器回调, 那时删控件树不安全 */
    const RouteOp op = this->pending_;
    this->pending_ = RouteOp::NONE;
    if(op != RouteOp::NONE)
    {
        this->apply(op);
    }
}

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 换页执行

void App::close_page()
{
    /* 先删页面容器 (连同整棵控件树), 再让内容对象收尾 (撤定时器/复原桌面图标/复位样式) */
    this->page_.reset();
    this->lock_view_.reset();
    this->setting_view_.reset();
    this->current_ = RouteOp::NONE;
}

void App::open_page(RouteOp op)
{
    this->close_page();

    this->page_.emplace(nullptr, true); /* 一级页: 挂全局根, 可见 */
    if(!this->page_->is_valid())
    {
        MT_LOG_ERROR(kTag, "page create failed (无 root / 槽位满)");
        this->page_.reset();
        return;
    }

    lv_obj_t* parent = this->page_->get_page();
    strip_page_style(parent);

    if(op == RouteOp::LOCK)
    {
        this->lock_view_.emplace(*this, parent);
        this->current_ = RouteOp::LOCK;
    }
    else
    {
        this->setting_view_.emplace(*this, parent);
        this->current_ = RouteOp::SETTING;
    }
    MT_LOG_INFO(kTag, "page \"%s\" in", (op == RouteOp::LOCK) ? kLockName : kSettingName);
}

void App::apply(RouteOp op)
{
    if(op == RouteOp::BACK)
    {
        /* 设置页回锁屏; 锁屏回桌面 (只剩外壳) */
        if(this->current_ == RouteOp::SETTING)
        {
            this->open_page(RouteOp::LOCK);
        }
        else
        {
            this->close_page();
            MT_LOG_INFO(kTag, "page closed, back to shell only");
        }
        return;
    }

    this->open_page(op);
}

const char* App::current_page_name() const
{
    if(this->current_ == RouteOp::LOCK)
    {
        return kLockName;
    }
    if(this->current_ == RouteOp::SETTING)
    {
        return kSettingName;
    }
    return "(none)";
}

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 返回键

void App::bind_back_key(lv_obj_t* obj)
{
    if(obj != nullptr)
    {
        lv_obj_add_event_cb(obj, App::back_key_cb, LV_EVENT_KEY, this);
    }
}

void App::back_key_cb(lv_event_t* e)
{
    App*                 self = static_cast<App*>(lv_event_get_user_data(e));
    const std::uint32_t* key = static_cast<const std::uint32_t*>(lv_event_get_param(e));
    if((self != nullptr) && (key != nullptr) && (*key == LV_KEY_ESC))
    {
        self->back(); /* 只排队: 正在派发事件的这个控件此刻还不能被删 */
    }
}
} // namespace ui
