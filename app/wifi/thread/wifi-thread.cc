#include "wifi-thread.hh"
#include <algorithm>
#include <cstring>
#include "esp_wifi.h"

namespace
{
    constexpr net::WifiRouter::Mode to_router_mode(app::WifiWorkMode mode) noexcept
    {
        switch(mode)
        {
            case app::WifiWorkMode::Sta:
                return net::WifiRouter::Mode::STA;
            case app::WifiWorkMode::Ap:
                return net::WifiRouter::Mode::AP;
            case app::WifiWorkMode::StaAp:
            default:
                return net::WifiRouter::Mode::STA_AP;
        }
    }

    constexpr app::WifiWorkMode from_router_mode(net::WifiRouter::Mode mode) noexcept
    {
        switch(mode)
        {
            case net::WifiRouter::Mode::STA:
                return app::WifiWorkMode::Sta;
            case net::WifiRouter::Mode::AP:
                return app::WifiWorkMode::Ap;
            case net::WifiRouter::Mode::STA_AP:
            default:
                return app::WifiWorkMode::StaAp;
        }
    }

    template <std::size_t N>
    std::string_view store_cstr(std::array<char, N>& dst, const char* src) noexcept
    {
        dst.fill('\0');
        if(src == nullptr)
            return {};
        const std::size_t len = std::min(std::strlen(src), N - 1U);
        if(len > 0U)
            std::memcpy(dst.data(), src, len);
        dst[len] = '\0';
        return std::string_view(dst.data(), len);
    }
} // namespace

namespace app
{
    WifiThread::WifiThread(WifiControlApi& api)
        : api_(api), config_(kDefaultWifiConfig), config_set_(true)
    {
    }

    void WifiThread::task_entry(void* parameter)
    {
        auto* self = static_cast<WifiThread*>(parameter);
        if(self != nullptr)
            self->thread();
    }

    bool WifiThread::wifi_system_init()
    {
        if(!config_set_)
            return false;

        router_.start(config_);
        wifi_enabled_ = true;
        return true;
    }

    net::WifiRouter& WifiThread::router() noexcept
    {
        return router_;
    }

    const net::WifiRouter& WifiThread::router() const noexcept
    {
        return router_;
    }

    void WifiThread::process_commands()
    {
        WifiCmd cmd{};
        while(api_.receive_cmd(cmd))
        {
            switch(cmd.type)
            {
                case WifiCmdType::Enable:
                    if(!wifi_enabled_)
                    {
                        if(esp_wifi_start() == ESP_OK)
                        {
                            wifi_enabled_ = true;
                            net::WifiRouter::Mode cur_mode = net::WifiRouter::Mode::STA_AP;
                            router_.get_mode(cur_mode);
                            if(cur_mode != net::WifiRouter::Mode::AP)
                                (void)esp_wifi_connect();
                        }
                    }
                    break;

                case WifiCmdType::Disable:
                    if(wifi_enabled_)
                    {
                        (void)router_.stop();
                        wifi_enabled_ = false;
                    }
                    break;

                case WifiCmdType::Reconnect:
                    if(wifi_enabled_)
                    {
                        net::WifiRouter::Mode cur_mode = net::WifiRouter::Mode::STA_AP;
                        router_.get_mode(cur_mode);
                        if(cur_mode != net::WifiRouter::Mode::AP)
                        {
                            (void)esp_wifi_disconnect();
                            (void)esp_wifi_connect();
                        }
                    }
                    break;

                case WifiCmdType::SetMode:
                    router_.change_mode(to_router_mode(cmd.target_mode));
                    break;

                case WifiCmdType::SetSsid:
                {
                    const auto target = to_router_mode(cmd.target_mode);
                    const std::string_view sv = (target == net::WifiRouter::Mode::STA)
                                                    ? store_cstr(sta_ssid_buf_, cmd.text.data())
                                                    : store_cstr(ap_ssid_buf_, cmd.text.data());
                    if(!sv.empty())
                        router_.change_ssid(target, sv);
                    break;
                }

                case WifiCmdType::SetPassword:
                {
                    const auto target = to_router_mode(cmd.target_mode);
                    const std::string_view sv = (target == net::WifiRouter::Mode::STA)
                                                    ? store_cstr(sta_pass_buf_, cmd.text.data())
                                                    : store_cstr(ap_pass_buf_, cmd.text.data());
                    router_.change_password(target, sv);
                    break;
                }

                case WifiCmdType::SetChannel:
                    router_.change_channel(cmd.value_u8);
                    break;

                case WifiCmdType::SetMaxLinks:
                    router_.change_max_link_num(cmd.value_u8);
                    break;

                case WifiCmdType::None:
                default:
                    break;
            }
        }
    }

    void WifiThread::publish_network_sample()
    {
        WifiNetSample sample{};
        sample.enabled    = wifi_enabled_;
        sample.sample_seq = ++sample_seq_;

        net::WifiRouter::Mode cur_mode = net::WifiRouter::Mode::STA_AP;
        router_.get_mode(cur_mode);
        sample.mode = from_router_mode(cur_mode);

        std::uint8_t cfg_channel = kWifiDefaultApChannel;
        router_.get_channel(cfg_channel);
        sample.channel = cfg_channel;

        if(wifi_enabled_)
        {
            if(cur_mode != net::WifiRouter::Mode::AP)
            {
                wifi_ap_record_t ap_info{};
                if(esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK)
                {
                    sample.sta_connected  = true;
                    sample.rssi_dbm       = ap_info.rssi;
                    sample.signal_quality = WifiControlApi::rssi_to_quality(ap_info.rssi);
                    if(ap_info.primary > 0U)
                        sample.channel = ap_info.primary;
                }
            }

            if(cur_mode != net::WifiRouter::Mode::STA)
            {
                wifi_sta_list_t sta_list{};
                if(esp_wifi_ap_get_sta_list(&sta_list) == ESP_OK)
                    sample.ap_clients = static_cast<std::uint8_t>(sta_list.num);
            }
        }

        (void)api_.publish_sample(sample);
    }

    void WifiThread::thread()
    {
        // 任务启动后内部自取 handle, 外部只读 (get)
        task_handle_ = xTaskGetCurrentTaskHandle();

        if(!wifi_system_init())
        {
            task_handle_ = nullptr;
            vTaskDelete(nullptr);
            return;
        }

        publish_network_sample();

        last_wake_time_ = xTaskGetTickCount();
        std::uint32_t elapsed_ms = 0U;
        for(;;)
        {
            process_commands();

            elapsed_ms += delay_ms_;
            if(elapsed_ms >= kWifiSampleIntervalMs)
            {
                elapsed_ms = 0U;
                publish_network_sample();
            }

            vTaskDelayUntil(&last_wake_time_, pdMS_TO_TICKS(delay_ms_));
        }
    }

    TaskHandle_t WifiThread::get_task_handle() const noexcept
    {
        return task_handle_;
    }

    std::uint32_t WifiThread::get_task_stack() const noexcept
    {
        return task_stack_;
    }

    const char* WifiThread::get_task_name() const noexcept
    {
        return task_name_;
    }

    std::uint16_t WifiThread::get_priority() const noexcept
    {
        return priority_;
    }

    void WifiThread::set_priority(std::uint16_t priority)
    {
        priority_ = priority;
    }
} // namespace app
