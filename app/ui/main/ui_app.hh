/**
 * @file ui_app.hh
 * @author H-000-H
 * @brief 一块屏的 UI 会话: 主窗口 + 页面容器 + 常驻外壳(桌面/顶栏) + 输入后端 + 每帧驱动
 * @note  页面体系换成"无继承"模型: MainWindow 拥有全局根, PageManage 拥有一个页面容器,
 *        页面内容就是普通类 (构造时在容器下建控件, 删容器即回收)。本类不再有页表和 enter/exit。
 * @note  换页必须排队到 tick: 跳页动机来自 LVGL 事件/定时器回调, 在回调里当场删控件树等于删掉
 *        LVGL 正在派发的那个对象 —— 崩溃。所以换页接口只写 pending, 到 tick 才动手。
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#ifndef UI_APP_HPP
#define UI_APP_HPP
#include "desktop.hh"
#include "lock_screen.hh"
#include "page-manage.hh"
#include "setting_main.hh"
#include "top_bar.hh"
#include <cstddef>
#include <cstdint>
#include <etl/optional.h>

namespace ui
{
// 输入后端(按键/指针): 这里只存指针, 定义见 indev/input_backend.hh
class InputBackend;

// 一块屏的 UI 会话
class App
{
public:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    App() = default;
    ~App() = default;

    App(const App&) = delete;
    App& operator=(const App&) = delete;
    App(App&&) = delete;
    App& operator=(App&&) = delete;

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 装输入后端 + 建桌面 + 建全局根 + 建顶栏
     * @param[in] disp  lv_display_t* 本会话服务的 display (不能为空)
     * @param[in] input InputBackend& 输入后端, 本类不接管所有权
     * @return bool 全部就绪返回 true
     */
    bool init(lv_display_t* disp, InputBackend& input);

    /**
     * @brief 换输入后端 (按键 ↔ 鼠标/触屏): 旧的 detach, 新的 attach 到本屏
     * @param[in] input InputBackend& 新后端
     * @return bool 新后端就绪返回 true
     */
    bool set_input(InputBackend& input);

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 前进到该名字的页 (旧页连同控件树一起收掉, 新页重建)
     * @param[in] name const char* 页面名 ("lock" / "setting")
     * @return bool 名字不认识返回 false
     */
    bool show_page(const char* name);

    /**
     * @brief 回上一页; 设置页回锁屏, 锁屏回桌面 (只剩外壳)
     * @return bool 本来就没页面返回 false
     */
    bool back();

    /**
     * @brief 清栈重开: 单页面模型下与 show_page 等价
     * @param[in] name const char* 页面名
     * @return bool 名字不认识返回 false
     */
    bool reset_to(const char* name);

    // 每帧: 执行攒下的换页请求 (页面无 tick 钩子, 定时器由 lv_timer_handler 驱动)
    void tick();

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    // 当前页名; 只剩外壳时为 "(none)"
    const char* current_page_name() const;

    // 当前是否有一页活着 (0 = 只剩外壳)
    std::size_t stack_depth() const { return (this->current_ == RouteOp::NONE) ? 0U : 1U; }

    // 桌面外壳 (页面挂控件树 / 改提示文字用)
    Desktop& get_desktop() { return this->desktop_; }

    // 顶栏外壳 (页面改状态栏项用)
    TopBar& get_top_bar() { return this->top_bar_; }

    // 本会话的 display
    lv_display_t* display() const { return this->disp_; }

    // 输入后端 (换模式/查状态用), 未装时为 nullptr
    InputBackend* get_input() const { return this->input_; }

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 焦点组: 页面构造时把自己的输入控件加进来
     * @return lv_group_t* 焦点组; 指针后端返回 nullptr, 调用方必须容忍
     */
    lv_group_t* get_group() const;

    /**
     * @brief 给一个可聚焦控件加"返回"处理: 收到 LV_KEY_ESC 就走 back()
     * @param[in] obj lv_obj_t* 能吃按键的控件 (通常是焦点入口)
     * @note  LVGL 的 keypad 只把键值发给当前焦点对象, 不向父级冒泡, 所以只能逐个控件绑
     */
    void bind_back_key(lv_obj_t* obj);
private:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    // 换页动作: 只在 App::tick 里被执行
    enum class RouteOp : std::uint8_t
    {
        NONE = 0U,
        LOCK,
        SETTING,
        BACK
    };

    // 排队一条换页请求 (只有一个槽位: 后到的覆盖先到的, 覆盖时打日志)
    bool queue(RouteOp op);

    // 执行一条换页请求
    void apply(RouteOp op);

    // 收掉当前页 (内容对象先走, 再删页面容器)
    void close_page();

    // 收掉当前页并重建指定页
    void open_page(RouteOp op);

    /**
     * @brief LVGL 事件回调适配 (user_data = this): 键值 == LV_KEY_ESC 就 back()
     * @param[in] e lv_event_t* LVGL 事件
     */
    static void back_key_cb(lv_event_t* e);

    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    MainWindow*                 window_ = nullptr;  // 全局根 (MainWindow::create, 静态存储)
    etl::optional<PageManage>   page_;              // 当前页面容器 (重建即换页)
    etl::optional<LockScreen>   lock_view_;         // 锁屏内容
    etl::optional<SettingMain>  setting_view_;      // 设置页内容
    Desktop                     desktop_;           // 常驻: 壁纸 + 场景根 + 提示文字
    TopBar                      top_bar_;           // 常驻: 顶部状态栏
    lv_display_t*               disp_ = nullptr;    // 本会话的 display
    InputBackend*               input_ = nullptr;   // 输入后端 (非拥有指针)
    RouteOp                     pending_ = RouteOp::NONE; // 攒着待执行的换页请求
    RouteOp                     current_ = RouteOp::NONE; // 当前页
};
} // namespace ui

#endif // UI_APP_HPP
