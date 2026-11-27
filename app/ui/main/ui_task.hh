/**
 * @file ui_task.hh
 * @author H-000-H
 * @brief UI 任务: 组合根(显示 port + 外壳 + 页面) + 线程壳
 * @note  页面由 App 在换页时按需构造/回收, 这里只留 port 与 app。
 * @note  驱动收敛在一个线程: lv_timer_handler 里有 already_running 自旋保护, 并发调用
 *        会被直接顶掉 —— 所以别打算"多开几个 UI 线程"。
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef UI_TASK_HPP
#define UI_TASK_HPP
#include "input_backend.hh"
#include "lvgl_port.hh"
#include "ui_app.hh"
#include <cstdint>

namespace app
{
class UiTask
{
public:
    static constexpr std::uint32_t kStackSize = 8192U;  // UI 线程栈 (字节)
    static constexpr std::uint8_t  kPriority = 12U;     // UI 线程优先级
    static constexpr std::uint32_t kLoopPeriodMs = 10U; // 主循环节拍, 与 lv_timer_handler 同拍

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 构造: 提交顶层静态绘制缓冲并拉起本屏 port (单实例, 无单例)
     * @param[in] panel_label  const char*   面板设备 label
     * @param[in] panel_occupy std::uint16_t 整屏分几块刷 (0 → 1)
     */
    UiTask(const char* panel_label, std::uint16_t panel_occupy);
    ~UiTask() = default;

    UiTask(const UiTask&) = delete;
    UiTask& operator=(const UiTask&) = delete;
    UiTask(UiTask&&) = delete;
    UiTask& operator=(UiTask&&) = delete;

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 线程体: 起本屏 → 死循环(驱动页面 + 唯一一次 lv_timer_handler)
     * @param[in] param void* UiTask 实例 (thread_register 传进来的 this)
     */
    static void thread(void* param);

    /**
     * @brief 注册 UI 任务到调度器
     * @param[in] input ui::InputBackend& 输入后端 (真机给 KeypadInput, PC 给 PointerInput)
     * @return bool 创建成功返回 true, 失败返回 false
     * @note  后端生命周期必须长于本任务: 本类只存指针, 不接管所有权
     */
    bool thread_register(ui::InputBackend& input);
private:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 起本屏: port.init → app.init → 顶栏 → 首页
     * @return bool 就绪返回 true
     * @note  只能在 UI 线程调 (里面会建 LVGL 对象)
     */
    bool prepare();

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    ui::LvglPort     port_;             // 显示 port (构造时交静态缓冲, 内部 init)
    ui::App           app_{};           // 外壳 + 主窗口 + 页面容器 + 输入后端
    ui::InputBackend* input_ = nullptr; // 输入后端 (非拥有指针)
};
} // namespace app

#endif // UI_TASK_HPP
