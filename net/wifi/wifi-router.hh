#ifndef WIFI_ROUTER_HH
#define WIFI_ROUTER_HH
/**
 * @brief WiFi 路由器 (STA / AP / STA_AP)
 */
#include <cstdint>
#include <string_view>
#include <variant>
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_wifi_types_generic.h"

namespace net
{
    class WifiRouter
    {
    public:
        enum class Mode
        {
            STA,
            AP,
            STA_AP,
        };

        /**
         * @brief WiFi 配置
         * @note  STA / AP 各自独立: 双模 (STA_AP) 时两边 ssid/password 不同, 不能共用一份
         */
        struct Config
        {
            /** @brief STA 配置 (连上游热点, 信道自动扫描) */
            struct Sta
            {
                std::string_view ssid;
                std::string_view password;
            };

            /** @brief AP 配置 (自己开的热点) */
            struct Ap
            {
                std::string_view ssid;
                std::string_view password;
                uint8_t          channel      = 1; /**< 信道 1..13 */
                uint8_t          max_link_num = 4; /**< 最大客户端数 */
            };

            Mode mode; /**< WiFi 模式 */
            Sta  sta;  /**< mode 含 STA 时使用 */
            Ap   ap;   /**< mode 含 AP 时使用 */
        };

        /** @brief WiFi 运行期状态快照 */
        struct Status
        {
            bool    enabled       = false;        /**< WiFi 射频是否运行中 */
            bool    sta_connected = false;        /**< STA 是否已关联上游 AP */
            int8_t  rssi          = -100;         /**< STA 信号强度 dBm */
            uint8_t channel       = 1;            /**< 当前工作信道 */
            uint8_t ap_clients    = 0;            /**< 本机 AP 当前连接客户端数 */
            Mode    mode          = Mode::STA_AP; /**< 当前工作模式 */
        };

        /** @brief 默认构造: 不做初始化, 需手动调 start() */
        WifiRouter();
        /** @brief 带参构造: 构造时直接 start(config) */
        explicit WifiRouter(const Config& config);
        ~WifiRouter();
        WifiRouter(WifiRouter&& other) = delete;
        WifiRouter& operator=(WifiRouter&& other) = delete;

        /* ---------------- 启动 / 停止 ---------------- */

        /** @brief 初始化 netif / event loop / wifi 并按 config 启动 (所有初始化都在这里) */
        void start(const Config& config);
        /** @brief 停止 WiFi (同时关掉自动重连) */
        bool stop();
        /** @brief 恢复已被 stop() 暂停的 WiFi */
        bool resume();
        /** @brief 触发 STA 手动重连 (仅运行中且含 STA 模式有效) */
        bool reconnect();

        /** @brief 获取当前 WiFi 运行状态 (信号强度 / 信道 / AP 客户端数等) */
        Status get_status() const;

        /* ---------------- SSID / 密码 ---------------- */

        /**
         * @brief 修改 SSID
         * @note  非 STA_AP 模式统一改当前模式的 SSID (忽略 mode 参数);
         *        STA_AP 下按 mode 选择: Mode::STA 改上联, Mode::AP 改热点;
         *        不传 mode 时默认改热点
         */
        void change_ssid(const std::string_view ssid);
        void change_ssid(Mode mode, const std::string_view ssid);

        /** @brief 修改密码 (规则同 change_ssid) */
        void change_password(const std::string_view password);
        void change_password(Mode mode, const std::string_view password);

        /**
         * @brief 获取 SSID
         * @note  非 STA_AP 模式固定返回当前模式的 SSID (忽略 mode 参数);
         *        STA_AP 下按 mode 选择: Mode::STA 取上联, Mode::AP 取热点;
         *        不传 mode 时默认取热点
         * @param[out] ssid 对应 SSID (指向 Config 内部数据)
         */
        void get_ssid(std::string_view& ssid) const;
        void get_ssid(Mode mode, std::string_view& ssid) const;

        /** @brief 获取密码 (规则同 get_ssid) */
        void get_password(std::string_view& password) const;
        void get_password(Mode mode, std::string_view& password) const;

        /* ---------------- AP 参数 ---------------- */

        void change_channel(const uint8_t channel);
        void change_max_link_num(const uint8_t max_link_num);
        void get_channel(uint8_t& channel) const;
        void get_max_link_num(uint8_t& max_link_num) const;

        /* ---------------- 模式 ---------------- */

        void change_mode(const Mode mode);
        void get_mode(Mode& mode) const;

    private:
        /** @brief STA_AP 双模: 两份配置同时存在 (variant 一次只装一个) */
        struct StaApConfig
        {
            wifi_sta_config_t sta;
            wifi_ap_config_t  ap;
        };
        using WifiConfig = std::variant<wifi_sta_config_t, wifi_ap_config_t, StaApConfig>;

        const char* const            TAG                = "WifiRouter";

        Config                       config_            = {};
        wifi_init_config_t           wifi_              = {};
        WifiConfig                   wifi_config_       = {};

        esp_netif_t*                 sta_netif_         = nullptr;
        esp_netif_t*                 ap_netif_          = nullptr;
        esp_event_handler_instance_t wifi_evt_inst_     = nullptr;
        esp_event_handler_instance_t ip_evt_inst_       = nullptr;
        esp_timer_handle_t           reconnect_timer_   = nullptr;

        bool                         reconnect_enabled_ = true;
        bool                         started_           = false;
        bool                         running_           = false;
        bool                         napt_enabled_      = false;

        /* ---------------- 内部实现 ---------------- */

        /** @brief 按 config_ 生成 IDF 配置 (variant) */
        WifiConfig make_config() const;
        /** @brief 下发 wifi_config_ (按模式调 set_config) */
        void apply();
        /** @brief 解析实际生效模式: 非 STA_AP 固定当前模式, STA_AP 按请求参数 */
        Mode resolve_mode(Mode requested) const;

        /** @brief netif / event loop / wifi 初始化 + 建重连定时器 */
        bool init_wifi();
        void register_events();
        void unregister_events();
        /** @brief 延时后重连 STA (避免断开后立刻狂连) */
        void schedule_reconnect();

        static void event_bridge(void* arg, esp_event_base_t base, int32_t id, void* data);
        void        handle_event(esp_event_base_t base, int32_t id, void* data);
        static void reconnect_timer_cb(void* arg);
    };
}
#endif
