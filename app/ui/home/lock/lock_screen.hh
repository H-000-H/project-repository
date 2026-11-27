/**
 * @file lock_screen.hh
 * @author H-000-H
 * @brief 锁屏页面: 控件树 + 页面状态 + 事件处理都在这儿
 * @note   持久数据(密码/锁定标志)不放这儿, 走 app::LockPassword 这个跨页面常驻服务 —— 页面删了它还在
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef LOCK_SCREEN_HPP
#define LOCK_SCREEN_HPP
#include "lock-password.hh"
#include "lvgl/lvgl.h"
#include <cstdint>

namespace ui
{
class App;

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 锁屏页面状态机
enum class LockState : std::uint8_t
{
    LOCKED,    // 等待输入
    UNLOCKING, // 密码正确, Welcome 提示显示中
    UNLOCKED   // 提示已收走, 已请求跳去设置页
};

/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
/* ------------------------------------------------------------------------------------------------------------------------------------------------ */
// 锁屏页内容: 构造即在 parent 下建控件树, 控件归 LVGL 父子树 (删页面即回收)
class LockScreen
{
public:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 构造并建控件树, 同时收起桌面图标、显示解锁提示
     * @param[in] app    App&       组合根引用, 页面靠它访问外壳与焦点组
     * @param[in] parent lv_obj_t*  挂载父对象 (页面容器)
     */
    LockScreen(App& app, lv_obj_t* parent);
    ~LockScreen();

    LockScreen(const LockScreen&) = delete;
    LockScreen& operator=(const LockScreen&) = delete;
    LockScreen(LockScreen&&) = delete;
    LockScreen& operator=(LockScreen&&) = delete;

    /**
     * @brief 提交一次密码 (输入框 ENTER 事件与外部模拟输入都走这里)
     * @param[in] input const char* 输入内容, 为空指针直接忽略
     */
    void on_submit(const char* input);
private:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 建锁屏控件树
     * @param[in] parent lv_obj_t* 挂载父对象
     */
    void create_widgets(lv_obj_t* parent);

    // 把输入框加进焦点组并聚焦
    void grab_focus();

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 显示提示文字并起 1.5s 一次性定时器
     * @param[in] text  const char* 提示内容
     * @param[in] color lv_color_t  文字颜色
     */
    void show_tip(const char* text, lv_color_t color);

    // 收走提示文字与定时器
    void clear_tip();

    // 提示定时器到期: 收提示, 成功路径推进到 UNLOCKED
    void on_tip_timeout();

    /**
     * @brief LVGL 事件回调适配: 原样转发给 on_submit
     * @param[in] e lv_event_t* LVGL 事件 (user_data = this)
     */
    static void enter_event_cb(lv_event_t* e);

    /**
     * @brief LVGL 定时器回调适配: 原样转发给 on_tip_timeout
     * @param[in] t lv_timer_t* LVGL 定时器 (user_data = this)
     */
    static void tip_timer_cb(lv_timer_t* t);

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    App&               app_;                                       // 组合根: 外壳与焦点组的入口
    app::LockPassword& store_ = app::LockPassword::get_instance(); // 常驻密码服务
    LockState          state_ = LockState::LOCKED;                 // 页面状态
    std::uint8_t       fail_count_ = 0U;                           // 连续失败次数

    /* 控件树根是页面容器下的玻璃卡片, 这里只留需要单独动的几个 */
    lv_obj_t*   root_ = nullptr;      // 玻璃卡片 (页面容器下)
    lv_obj_t*   textarea_ = nullptr;  // 密码输入框 (根的第一个子节点)
    lv_obj_t*   tip_label_ = nullptr; // 提示标签
    lv_timer_t* tip_timer_ = nullptr; // 提示 1.5s 一次性定时器
    lv_style_t  style_glass_;         // 玻璃卡片样式
};
} // namespace ui

#endif // LOCK_SCREEN_HPP
