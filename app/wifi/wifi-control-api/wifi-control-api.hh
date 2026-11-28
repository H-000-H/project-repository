#ifndef WIFI_CONTROL_API_HH
#define WIFI_CONTROL_API_HH
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include "etl/queue_spsc_atomic.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace app
{
inline constexpr std::size_t kWifiCmdQueueCapacity    = 8U;
inline constexpr std::size_t kWifiSampleQueueCapacity = 16U;
inline constexpr std::size_t kWifiSsidMaxLen          = 32U;
inline constexpr std::size_t kWifiPasswordMaxLen      = 64U;
inline constexpr std::int8_t kWifiRssiDisconnected    = -100;

/**
 * @brief 应用层 WiFi 工作模式
 */
enum class WifiWorkMode : std::uint8_t
{
    Sta,
    Ap,
    StaAp,
};

/**
 * @brief UI -> WiFi 线程的控制命令类型
 */
enum class WifiCmdType : std::uint8_t
{
    None,
    Enable,      /**< 开启 / 恢复 WiFi */
    Disable,     /**< 关闭 WiFi */
    Reconnect,   /**< 重新连接上游 AP */
    SetMode,     /**< 切换工作模式 (target_mode) */
    SetSsid,     /**< 修改 SSID (target_mode + text) */
    SetPassword, /**< 修改密码 (target_mode + text) */
    SetChannel,  /**< 修改 AP 信道 (value_u8: 1..13) */
    SetMaxLinks, /**< 修改 AP 最大连接数 (value_u8 >= 1) */
};

/**
 * @brief 跨线程值传递命令包
 */
struct WifiCmd
{
    WifiCmdType                             type        = WifiCmdType::None;
    WifiWorkMode                            target_mode = WifiWorkMode::StaAp;
    std::uint8_t                            value_u8    = 0U;
    std::array<char, kWifiPasswordMaxLen + 1U> text     = {};
};

/**
 * @brief WiFi 线程 -> UI 线程的网络状态采样点 (状态显示与信号折线图)
 */
struct WifiNetSample
{
    bool          enabled        = false;                  /**< WiFi 射频是否开启 */
    bool          sta_connected  = false;                  /**< STA 是否已连上上游热点 */
    std::int8_t   rssi_dbm       = kWifiRssiDisconnected;  /**< 当前信号强度 dBm */
    std::uint8_t  signal_quality = 0U;                     /**< 信号质量 0..100 */
    std::uint8_t  ap_clients     = 0U;                     /**< 连入本机 AP 的客户端数量 */
    std::uint8_t  channel        = 1U;                     /**< 当前信道 */
    WifiWorkMode  mode           = WifiWorkMode::StaAp;    /**< 当前工作模式 */
    std::uint32_t sample_seq     = 0U;                     /**< 递增采样序号 */
};

/**
 * @brief WiFi 控制与状态 API: UI 线程与 WiFi 线程之间的无锁双向通道 + 命令唤醒信号量
 * @note
 *  - 命令通道 (UI -> WiFi): SPSC 原子队列 + 静态二值信号量即时唤醒 
 *  - 采样通道 (WiFi -> UI): SPSC 原子队列
 */
class WifiControlApi
{
public:
    using WakeCallback = void (*)(void* ctx);

    WifiControlApi() noexcept;
    ~WifiControlApi() noexcept;

    WifiControlApi(const WifiControlApi&)            = delete;
    WifiControlApi& operator=(const WifiControlApi&) = delete;

    /** @brief 获取进程内默认共享实例 (也可由组装层显式注入自定义实例) */
    static WifiControlApi& instance() noexcept;

    /** @brief 将 RSSI (dBm) 变成 0..100 信号质量 (-100dBm -> 0, >= -50dBm -> 100) */
    static constexpr std::uint8_t rssi_to_quality(std::int8_t rssi_dbm) noexcept
    {
        if(rssi_dbm <= -100)
            return 0U;
        if(rssi_dbm >= -50)
            return 100U;
        return static_cast<std::uint8_t>((static_cast<int>(rssi_dbm) + 100) * 2);
    }

    /* ---------------- UI 侧: 发送控制命令 ---------------- */
    bool send_cmd(const WifiCmd& cmd) noexcept;
    bool set_enabled(bool enable) noexcept;
    bool reconnect() noexcept;
    bool set_mode(WifiWorkMode mode) noexcept;
    bool set_ssid(WifiWorkMode target, std::string_view ssid) noexcept;
    bool set_password(WifiWorkMode target, std::string_view password) noexcept;
    bool set_channel(std::uint8_t channel) noexcept;
    bool set_max_links(std::uint8_t max_links) noexcept;

    /* ---------------- WiFi 线程侧: 阻塞等待 / 消费命令 & 发布采样 ---------------- */
    /** @brief 阻塞等待新命令信号量 (有命令立刻返回 true; 超时返回 false) */
    bool wait_cmd(std::uint32_t timeout_ms) noexcept;
    bool receive_cmd(WifiCmd& out) noexcept;
    bool cmd_empty() const noexcept;
    bool publish_sample(const WifiNetSample& sample) noexcept;

    /* ---------------- UI 侧: 读取网络状态采样 & 注册唤醒回调 ---------------- */
    /** @brief 注册采样到达唤醒钩子 (WiFi 线程 publish_sample 后回调, 用于 Give UI 信号量) */
    void set_sample_wake_cb(WakeCallback cb, void* ctx) noexcept;
    bool receive_sample(WifiNetSample& out) noexcept;
    bool sample_empty() const noexcept;

private:
    static void copy_text(std::array<char, kWifiPasswordMaxLen + 1U>& dst,
                          std::string_view src,
                          std::size_t max_len) noexcept;

    etl::queue_spsc_atomic<WifiCmd, kWifiCmdQueueCapacity>          cmd_queue_;
    etl::queue_spsc_atomic<WifiNetSample, kWifiSampleQueueCapacity> sample_queue_;
    StaticSemaphore_t                                               cmd_sem_buf_{};
    SemaphoreHandle_t                                               cmd_sem_        = nullptr;
    WakeCallback                                                    sample_wake_cb_ = nullptr;
    void*                                                           sample_wake_ctx_ = nullptr;
};
} // namespace app
#endif
