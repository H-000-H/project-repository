#ifndef WIFI_THREAD_HH
#define WIFI_THREAD_HH
#include <array>
#include <cstdint>
#include <string_view>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi-control-api.hh"
#include "wifi-router.hh"

namespace app
{
inline constexpr net::WifiRouter::Mode kWifiDefaultMode       = net::WifiRouter::Mode::STA_AP;
inline constexpr std::string_view      kWifiDefaultStaSsid    = "upstream-ssid";
inline constexpr std::string_view      kWifiDefaultStaPass    = "12345678";
inline constexpr std::string_view      kWifiDefaultApSsid     = "wifi-rounter";
inline constexpr std::string_view      kWifiDefaultApPass     = "12345678";
inline constexpr std::uint8_t          kWifiDefaultApChannel  = 1U;
inline constexpr std::uint8_t          kWifiDefaultApMaxLinks = 4U;

inline constexpr std::uint32_t         kWifiPollIntervalMs    = 200U;
inline constexpr std::uint32_t         kWifiSampleIntervalMs  = 1000U;

inline constexpr net::WifiRouter::Config kDefaultWifiConfig{
    .mode = kWifiDefaultMode,
    .sta  =
        {
            .ssid     = kWifiDefaultStaSsid,
            .password = kWifiDefaultStaPass,
        },
    .ap   =
        {
            .ssid         = kWifiDefaultApSsid,
            .password     = kWifiDefaultApPass,
            .channel      = kWifiDefaultApChannel,
            .max_link_num = kWifiDefaultApMaxLinks,
        },
};

/**
 * @brief WiFi 线程: 组合持有 net::WifiRouter, 消费 WifiControlApi 命令并定时上报网络状态采样
 * @note 默认配置由 kDefaultWifiConfig 提供; handle 由 thread() 启动后内部保存, 外部只读
 */
class WifiThread
{
public:
    explicit WifiThread(WifiControlApi& api = WifiControlApi::instance());
    ~WifiThread() = default;

    // FreeRTOS 任务入口
    static void task_entry(void* parameter);

    // 任务主循环
    void thread();

    // 访问组合持有的路由器对象
    net::WifiRouter& router() noexcept;
    const net::WifiRouter& router() const noexcept;

    TaskHandle_t get_task_handle() const noexcept;
    std::uint32_t get_task_stack() const noexcept;
    const char* get_task_name() const noexcept;
    std::uint16_t get_priority() const noexcept;
    void set_priority(std::uint16_t priority);

private:
    bool wifi_system_init();
    void process_commands();
    void publish_network_sample();

    WifiControlApi&         api_;
    net::WifiRouter         router_;
    TickType_t              last_wake_time_ = 0;
    std::uint32_t           delay_ms_       = kWifiPollIntervalMs;
    const char*             task_name_      = "wifi-thread";
    TaskHandle_t            task_handle_    = nullptr;
    std::uint16_t           priority_       = 4U;
    std::uint32_t           task_stack_     = 4096U;

    net::WifiRouter::Config config_         = {};
    bool                    config_set_     = false;
    bool                    wifi_enabled_   = false;
    std::uint32_t           sample_seq_     = 0U;

    // 持久化字符串缓冲, 保证传给 WifiRouter::change_ssid/password 的 string_view 始终有效
    std::array<char, kWifiSsidMaxLen + 1U>     sta_ssid_buf_ = {};
    std::array<char, kWifiPasswordMaxLen + 1U> sta_pass_buf_ = {};
    std::array<char, kWifiSsidMaxLen + 1U>     ap_ssid_buf_  = {};
    std::array<char, kWifiPasswordMaxLen + 1U> ap_pass_buf_  = {};
};
} // namespace app
#endif
