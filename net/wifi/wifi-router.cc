#include "wifi-router.hh"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi_default.h"
#include <algorithm>
#include <cstring>
namespace net
{
    WifiRouter::WifiRouter() = default;

    WifiRouter::WifiRouter(const Config& config)
    {
        start(config);
    }

    WifiRouter::~WifiRouter()
    {
        reconnect_enabled_ = false;

        if (reconnect_timer_)
        {
            (void)esp_timer_stop(reconnect_timer_);
            (void)esp_timer_delete(reconnect_timer_);
            reconnect_timer_ = nullptr;
        }

        unregister_events();

        (void)esp_wifi_stop();
        (void)esp_wifi_deinit();

        if (ap_netif_)
        {
            esp_netif_destroy_default_wifi(ap_netif_);
            ap_netif_ = nullptr;
        }
        if (sta_netif_)
        {
            esp_netif_destroy_default_wifi(sta_netif_);
            sta_netif_ = nullptr;
        }
    }

    void WifiRouter::start(const Config& config)
    {
        if (started_)
        {
            ESP_LOGW(TAG, "already started, ignore");
            return;
        }

        config_ = config;
        reconnect_enabled_ = (config_.mode != Mode::AP);

        if (!init_wifi())
        {
            ESP_LOGE(TAG, "wifi init failed");
            return;
        }

        started_ = true;
        register_events();

        switch (config_.mode)
        {
        case Mode::AP:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
            break;
        case Mode::STA:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
            break;
        case Mode::STA_AP:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
            break;
        }

        wifi_config_ = make_config();
        apply();

        /* 启动后驱动投递 STA_START / AP_START 事件, 由事件回调触发首次连接 */
        ESP_ERROR_CHECK(esp_wifi_start());
        running_ = true;
    }

    bool WifiRouter::init_wifi()
    {
        esp_err_t err = esp_netif_init();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
            return false;

        err = esp_event_loop_create_default();
        if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
            return false;

        /* 按模式建默认 netif (双模两套都要) */
        if (config_.mode != Mode::AP)
        {
            sta_netif_ = esp_netif_create_default_wifi_sta();
            if (!sta_netif_)
                return false;
        }
        if (config_.mode != Mode::STA)
        {
            ap_netif_ = esp_netif_create_default_wifi_ap();
            if (!ap_netif_)
                return false;
        }

        wifi_ = WIFI_INIT_CONFIG_DEFAULT();
        err = esp_wifi_init(&wifi_);
        if (err != ESP_OK)
            return false;

        const esp_timer_create_args_t timer_args = {
            .callback              = &WifiRouter::reconnect_timer_cb,
            .arg                   = this,
            .dispatch_method       = ESP_TIMER_TASK,
            .name                  = "wifi_reconnect",
            .skip_unhandled_events = false,
        };
        return esp_timer_create(&timer_args, &reconnect_timer_) == ESP_OK;
    }

    void WifiRouter::register_events()
    {
        ESP_ERROR_CHECK(esp_event_handler_instance_register(
            WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiRouter::event_bridge, this,
            &wifi_evt_inst_));
        ESP_ERROR_CHECK(esp_event_handler_instance_register(
            IP_EVENT, IP_EVENT_STA_GOT_IP, &WifiRouter::event_bridge, this,
            &ip_evt_inst_));
    }

    void WifiRouter::unregister_events()
    {
        if (wifi_evt_inst_)
        {
            (void)esp_event_handler_instance_unregister(
                WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_evt_inst_);
            wifi_evt_inst_ = nullptr;
        }
        if (ip_evt_inst_)
        {
            (void)esp_event_handler_instance_unregister(
                IP_EVENT, IP_EVENT_STA_GOT_IP, ip_evt_inst_);
            ip_evt_inst_ = nullptr;
        }
    }

    void WifiRouter::schedule_reconnect()
    {
        if (!reconnect_enabled_ || !reconnect_timer_)
            return;
        /* 已在计时则重来, 保证断连后只连一次 */
        (void)esp_timer_stop(reconnect_timer_);
        (void)esp_timer_start_once(reconnect_timer_, 2 * 1000 * 1000); /* 2s */
    }

    void WifiRouter::event_bridge(void* arg, esp_event_base_t base, int32_t id,
                                  void* data)
    {
        static_cast<WifiRouter*>(arg)->handle_event(base, id, data);
    }

    void WifiRouter::handle_event(esp_event_base_t base, int32_t id, void* data)
    {
        if (base == WIFI_EVENT)
        {
            switch (id)
            {
            case WIFI_EVENT_STA_START:
                ESP_LOGI(TAG, "STA started, connecting...");
                (void)esp_wifi_connect();
                break;
            case WIFI_EVENT_STA_DISCONNECTED:
            {
                const auto* ev = static_cast<const wifi_event_sta_disconnected_t*>(data);
                const unsigned reason = ev ? ev->reason : 0U;
                ESP_LOGW(TAG, "STA disconnected (reason=%u), retry in 2s", reason);
                schedule_reconnect();
                break;
            }
            default:
                break;
            }
        }
        else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        {
            const auto* ev = static_cast<const ip_event_got_ip_t*>(data);
            ESP_LOGI(TAG, "STA got ip: " IPSTR, IP2STR(&ev->ip_info.ip));

            /* 双模: 让 AP 侧客户端经 STA 出口上网 (NAT) */
            if (config_.mode != Mode::STA && ap_netif_ && !napt_enabled_)
            {
                if (esp_netif_napt_enable(ap_netif_) == ESP_OK)
                {
                    napt_enabled_ = true;
                    ESP_LOGI(TAG, "NAPT enabled on AP netif");
                }
                else
                {
                    ESP_LOGW(TAG, "NAPT enable failed (need CONFIG_LWIP_IPV4_NAPT)");
                }
            }
        }
    }

    void WifiRouter::reconnect_timer_cb(void* arg)
    {
        auto* self = static_cast<WifiRouter*>(arg);
        if (self->reconnect_enabled_)
        {
            (void)esp_wifi_connect();
        }
    }

    WifiRouter::WifiConfig WifiRouter::make_config() const
    {
        wifi_sta_config_t sta = {};
        std::memcpy(sta.ssid, config_.sta.ssid.data(),
            std::min(config_.sta.ssid.size(), sizeof(sta.ssid)));
        std::memcpy(sta.password, config_.sta.password.data(),
            std::min(config_.sta.password.size(), sizeof(sta.password)-1));

        wifi_ap_config_t ap = {};
        const auto ap_ssid_len = std::min(config_.ap.ssid.size(), sizeof(ap.ssid));
        ap.ssid_len = static_cast<uint8_t>(ap_ssid_len);
        std::memcpy(ap.ssid, config_.ap.ssid.data(), ap_ssid_len);
        std::memcpy(ap.password, config_.ap.password.data(),
            std::min(config_.ap.password.size(), sizeof(ap.password)-1));
        ap.authmode = WIFI_AUTH_WPA2_PSK;
        ap.channel = config_.ap.channel;
        ap.max_connection = config_.ap.max_link_num;

        switch (config_.mode)
        {
        case Mode::AP:
            return ap;
        case Mode::STA:
            return sta;
        case Mode::STA_AP:
            return StaApConfig{sta, ap};
        }
        return sta;
    }

    void WifiRouter::apply()
    {
        /* C API 只接受 wifi_config_t* (union) */
        wifi_config_t raw = {};

        if (auto sta = std::get_if<wifi_sta_config_t>(&wifi_config_))
        {
            raw.sta = *sta;
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &raw));
        }
        else if (auto ap = std::get_if<wifi_ap_config_t>(&wifi_config_))
        {
            raw.ap = *ap;
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &raw));
        }
        else
        {
            auto& both = std::get<StaApConfig>(wifi_config_);
            raw.sta = both.sta;
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &raw));
            raw.ap = both.ap;
            ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &raw));
        }
    }

    bool WifiRouter::stop()
    {
        reconnect_enabled_ = false;
        if (reconnect_timer_)
            (void)esp_timer_stop(reconnect_timer_);
        if (esp_wifi_stop() != ESP_OK)
            return false;
        running_ = false;
        return true;
    }

    bool WifiRouter::resume()
    {
        if (!started_)
            return false;
        if (running_)
            return true;

        reconnect_enabled_ = (config_.mode != Mode::AP);
        if (esp_wifi_start() != ESP_OK)
            return false;
        running_ = true;
        return true;
    }

    bool WifiRouter::reconnect()
    {
        if (!running_ || config_.mode == Mode::AP)
            return false;

        if (reconnect_timer_)
            (void)esp_timer_stop(reconnect_timer_);
        (void)esp_wifi_disconnect();
        return esp_wifi_connect() == ESP_OK;
    }

    WifiRouter::Status WifiRouter::get_status() const
    {
        Status st{};
        st.enabled = running_;
        st.mode    = config_.mode;
        st.channel = config_.ap.channel;

        if (!running_)
            return st;

        if (config_.mode != Mode::AP)
        {
            wifi_ap_record_t ap_info{};
            if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK)
            {
                st.sta_connected = true;
                st.rssi          = ap_info.rssi;
                if (ap_info.primary > 0U)
                    st.channel = ap_info.primary;
            }
        }

        if (config_.mode != Mode::STA)
        {
            wifi_sta_list_t sta_list{};
            if (esp_wifi_ap_get_sta_list(&sta_list) == ESP_OK)
                st.ap_clients = static_cast<uint8_t>(sta_list.num);
        }

        return st;
    }

    void WifiRouter::change_ssid(const std::string_view ssid)
    {
        change_ssid(Mode::AP, ssid);
    }

    void WifiRouter::change_ssid(Mode mode, const std::string_view ssid)
    {
        if (resolve_mode(mode) == Mode::STA)
            config_.sta.ssid = ssid;
        else
            config_.ap.ssid = ssid;

        wifi_config_ = make_config();
        apply();

        /* 改了 STA 侧需重新连接才生效 */
        if (resolve_mode(mode) == Mode::STA)
        {
            (void)esp_wifi_disconnect();
            (void)esp_wifi_connect();
        }
    }

    void WifiRouter::change_password(const std::string_view password)
    {
        change_password(Mode::AP, password);
    }

    void WifiRouter::change_password(Mode mode, const std::string_view password)
    {
        if (resolve_mode(mode) == Mode::STA)
            config_.sta.password = password;
        else
            config_.ap.password = password;

        wifi_config_ = make_config();
        apply();

        if (resolve_mode(mode) == Mode::STA)
        {
            (void)esp_wifi_disconnect();
            (void)esp_wifi_connect();
        }
    }

    void WifiRouter::change_channel(uint8_t channel)
    {
        if (channel < 1 || channel > 13)
        {
            ESP_LOGE(TAG, "channel %d is out of range", channel);
            return;
        }
        config_.ap.channel = channel;
        wifi_config_ = make_config();
        apply();
    }

    void WifiRouter::change_max_link_num(uint8_t max_link_num)
    {
        if (max_link_num == 0)
        {
            ESP_LOGE(TAG, "max_link_num %d is invalid", max_link_num);
            return;
        }

        config_.ap.max_link_num = max_link_num;
        wifi_config_ = make_config();
        apply();
    }

    void WifiRouter::change_mode(Mode mode)
    {
        /* 运行期切模式不走 init_wifi, 目标模式用到的 netif 需先补齐 */
        if (mode != Mode::STA && !ap_netif_)
        {
            ap_netif_ = esp_netif_create_default_wifi_ap();
            if (!ap_netif_)
            {
                ESP_LOGE(TAG, "create ap netif failed");
                return;
            }
        }
        if (mode != Mode::AP && !sta_netif_)
        {
            sta_netif_ = esp_netif_create_default_wifi_sta();
            if (!sta_netif_)
            {
                ESP_LOGE(TAG, "create sta netif failed");
                return;
            }
        }

        config_.mode = mode;
        reconnect_enabled_ = (mode != Mode::AP);

        switch (mode)
        {
        case Mode::AP:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
            break;
        case Mode::STA:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
            break;
        case Mode::STA_AP:
            ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
            break;
        }

        wifi_config_ = make_config();
        apply();

        if (mode != Mode::AP)
        {
            (void)esp_wifi_disconnect();
            (void)esp_wifi_connect();
        }
    }

    void WifiRouter::get_password(std::string_view& password) const
    {
        get_password(Mode::AP, password);
    }

    void WifiRouter::get_password(Mode mode, std::string_view& password) const
    {
        password = (resolve_mode(mode) == Mode::STA) ? config_.sta.password
                                                     : config_.ap.password;
    }

    void WifiRouter::get_channel(uint8_t& channel) const
    {
        channel = config_.ap.channel;
    }

    void WifiRouter::get_max_link_num(uint8_t& max_link_num) const
    {
        max_link_num = config_.ap.max_link_num;
    }

    void WifiRouter::get_mode(Mode& mode) const
    {
        mode = config_.mode;
    }

    void WifiRouter::get_ssid(std::string_view& ssid) const
    {
        get_ssid(Mode::AP, ssid);
    }

    void WifiRouter::get_ssid(Mode mode, std::string_view& ssid) const
    {
        ssid = (resolve_mode(mode) == Mode::STA) ? config_.sta.ssid
                                                 : config_.ap.ssid;
    }

    WifiRouter::Mode WifiRouter::resolve_mode(Mode requested) const
    {
        /* 非 STA_AP 模式: 永远用当前模式 (忽略请求参数);
           STA_AP 下才按请求参数选, 非 STA 一律按热点 */
        if (config_.mode != Mode::STA_AP)
            return config_.mode;
        return (requested == Mode::STA) ? Mode::STA : Mode::AP;
    }
}
