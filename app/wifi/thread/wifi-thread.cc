#include "wifi-thread.hh"
#include <algorithm>
#include <cstring>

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
                    (void)router_.resume();
                    break;

                case WifiCmdType::Disable:
                    (void)router_.stop();
                    break;

                case WifiCmdType::Reconnect:
                    (void)router_.reconnect();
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
        const net::WifiRouter::Status st = router_.get_status();

        WifiNetSample sample{};
        sample.enabled        = st.enabled;
        sample.sta_connected  = st.sta_connected;
        sample.rssi_dbm       = st.rssi;
        sample.signal_quality = st.sta_connected ? WifiControlApi::rssi_to_quality(st.rssi) : 0U;
        sample.ap_clients     = st.ap_clients;
        sample.channel        = st.channel;
        sample.mode           = from_router_mode(st.mode);
        sample.sample_seq     = ++sample_seq_;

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

        TickType_t       last_sample_tick = xTaskGetTickCount();
        const TickType_t sample_period    = pdMS_TO_TICKS(kWifiSampleIntervalMs);
        for(;;)
        {
            // 阻塞等 200ms 信号量: UI 发命令立即唤醒, 无命令时不空转
            const bool signaled = api_.wait_cmd(wait_timeout_ms_);
            if(signaled || !api_.cmd_empty())
            {
                process_commands();
                publish_network_sample();
                last_sample_tick = xTaskGetTickCount();
                continue;
            }

            const TickType_t now = xTaskGetTickCount();
            if((now - last_sample_tick) >= sample_period)
            {
                last_sample_tick = now;
                publish_network_sample();
            }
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
