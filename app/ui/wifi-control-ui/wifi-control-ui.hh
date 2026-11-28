#ifndef WIFI_CONTROL_UI_HH
#define WIFI_CONTROL_UI_HH
#include <cstdint>
#include "page-manage.hh"
#include "page-layout.hh"
#include "wifi-control-api.hh"

namespace app
{
inline constexpr std::uint32_t kWifiChartPointCount = 24U;
inline constexpr std::uint32_t kWifiUiPollPeriodMs  = 250U;

/**
 * @brief WiFi 控制与网络监测页面 (控制开关 + 重连操作 + 实时信号质量折线图)
 * @note 只依赖 ui 组件与 WifiControlApi, 不直接引用 esp_wifi 或 net::WifiRouter
 */
class WifiControlUi
{
public:
    explicit WifiControlUi(WifiControlApi& api = WifiControlApi::instance());
    ~WifiControlUi();

    WifiControlUi(const WifiControlUi&)            = delete;
    WifiControlUi& operator=(const WifiControlUi&) = delete;

    // 本页句柄 (供 router 入栈/查找)
    ui::PageManage& page() noexcept;
    ui::PageLayout& layout() noexcept;

private:
    void poll_samples();
    void apply_sample(const WifiNetSample& sample);

    static void switch_event_cb(lv_event_t* e);
    static void reconnect_event_cb(lv_event_t* e);
    static void poll_timer_cb(lv_timer_t* timer);

    WifiControlApi&    api_;
    ui::PageManage     page_;
    ui::PageLayout     layout_;

    lv_obj_t*          status_dot_     = nullptr;
    lv_obj_t*          status_badge_   = nullptr;
    lv_obj_t*          wlan_switch_    = nullptr;
    lv_obj_t*          meta_label_     = nullptr;
    lv_obj_t*          chart_val_lbl_  = nullptr;
    lv_obj_t*          net_chart_      = nullptr;
    lv_chart_series_t* signal_series_  = nullptr;
    lv_timer_t*        poll_timer_     = nullptr;
    bool               syncing_switch_ = false;
};
} // namespace app
#endif
