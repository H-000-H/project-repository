#ifndef SETTING_MAIN_HPP
#define SETTING_MAIN_HPP
/*设置页内容: 构造即在 parent 下建控件树, 控件归 LVGL 父子树*/
#include "lvgl/lvgl.h"

namespace ui
{
class App;

// 设置页
class SettingMain
{
public:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /**
     * @brief 构造并建设置页控件树
     * @param[in] app    App&      组合根引用
     * @param[in] parent lv_obj_t* 挂载父对象 (页面容器)
     */
    SettingMain(App& app, lv_obj_t* parent);
    ~SettingMain() = default;
    SettingMain(const SettingMain&) = delete;
    SettingMain& operator=(const SettingMain&) = delete;
    SettingMain(SettingMain&&) = delete;
    SettingMain& operator=(SettingMain&&) = delete;
private:
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    // 把焦点入口加进焦点组并聚焦
    void grab_focus();

    // 创建滚轮
    bool create_scroll();

    // 创建网络选项
    bool create_option_net();

    // 电源选项
    bool create_option_power();

    // 蓝牙选项
    bool create_option_blue();
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    /* ------------------------------------------------------------------------------------------------------------------------------------------------ */
    App&      app_;                         /**< 组合根引用 */
    lv_obj_t* root_ = nullptr;              /**< 页面外壳 (页面容器下) */
    lv_obj_t* scroll_ = nullptr;            /**< 滚动轴 (父节点是 root) */
    lv_obj_t* option_net_ = nullptr;        /**< 网络选项 */
    lv_obj_t* option_net_text_ = nullptr;   /**< 网络选项文字 */
    lv_obj_t* option_power_ = nullptr;      /**< 电源选项 */
    lv_obj_t* option_power_text_ = nullptr; /**< 电源选项文字 */
    lv_obj_t* option_blue_ = nullptr;       /**< 蓝牙选项 */
    lv_obj_t* option_blue_text_ = nullptr;  /**< 蓝牙选项文字 */
};
} // namespace ui

#endif // SETTING_MAIN_HPP
