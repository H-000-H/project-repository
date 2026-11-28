#include "wifi-control-api.hh"
#include <algorithm>
#include <cstring>

namespace app
{
    WifiControlApi::WifiControlApi() noexcept
        : cmd_sem_(xSemaphoreCreateBinaryStatic(&cmd_sem_buf_))
    {
    }

    WifiControlApi::~WifiControlApi() noexcept
    {
        if(cmd_sem_ != nullptr)
        {
            vSemaphoreDelete(cmd_sem_);
            cmd_sem_ = nullptr;
        }
    }

    WifiControlApi& WifiControlApi::instance() noexcept
    {
        static WifiControlApi s_api;
        return s_api;
    }

    void WifiControlApi::copy_text(std::array<char, kWifiPasswordMaxLen + 1U>& dst,
                                   std::string_view src,
                                   std::size_t max_len) noexcept
    {
        dst.fill('\0');
        const std::size_t limit = std::min(max_len, dst.size() - 1U);
        const std::size_t len   = std::min(src.size(), limit);
        if(len > 0U)
            std::memcpy(dst.data(), src.data(), len);
        dst[len] = '\0';
    }

    bool WifiControlApi::send_cmd(const WifiCmd& cmd) noexcept
    {
        if(cmd.type == WifiCmdType::None)
            return false;
        if(!cmd_queue_.push(cmd))
            return false;
        if(cmd_sem_ != nullptr)
            (void)xSemaphoreGive(cmd_sem_);
        return true;
    }

    bool WifiControlApi::set_enabled(bool enable) noexcept
    {
        WifiCmd cmd{};
        cmd.type = enable ? WifiCmdType::Enable : WifiCmdType::Disable;
        return send_cmd(cmd);
    }

    bool WifiControlApi::reconnect() noexcept
    {
        WifiCmd cmd{};
        cmd.type = WifiCmdType::Reconnect;
        return send_cmd(cmd);
    }

    bool WifiControlApi::set_mode(WifiWorkMode mode) noexcept
    {
        WifiCmd cmd{};
        cmd.type        = WifiCmdType::SetMode;
        cmd.target_mode = mode;
        return send_cmd(cmd);
    }

    bool WifiControlApi::set_ssid(WifiWorkMode target, std::string_view ssid) noexcept
    {
        if(ssid.empty())
            return false;

        WifiCmd cmd{};
        cmd.type        = WifiCmdType::SetSsid;
        cmd.target_mode = target;
        copy_text(cmd.text, ssid, kWifiSsidMaxLen);
        return send_cmd(cmd);
    }

    bool WifiControlApi::set_password(WifiWorkMode target, std::string_view password) noexcept
    {
        WifiCmd cmd{};
        cmd.type        = WifiCmdType::SetPassword;
        cmd.target_mode = target;
        copy_text(cmd.text, password, kWifiPasswordMaxLen);
        return send_cmd(cmd);
    }

    bool WifiControlApi::set_channel(std::uint8_t channel) noexcept
    {
        if((channel < 1U) || (channel > 13U))
            return false;

        WifiCmd cmd{};
        cmd.type     = WifiCmdType::SetChannel;
        cmd.value_u8 = channel;
        return send_cmd(cmd);
    }

    bool WifiControlApi::set_max_links(std::uint8_t max_links) noexcept
    {
        if(max_links == 0U)
            return false;

        WifiCmd cmd{};
        cmd.type     = WifiCmdType::SetMaxLinks;
        cmd.value_u8 = max_links;
        return send_cmd(cmd);
    }

    bool WifiControlApi::wait_cmd(std::uint32_t timeout_ms) noexcept
    {
        if(cmd_sem_ == nullptr)
            return !cmd_queue_.empty();
        return xSemaphoreTake(cmd_sem_, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
    }

    bool WifiControlApi::receive_cmd(WifiCmd& out) noexcept
    {
        return cmd_queue_.pop(out);
    }

    bool WifiControlApi::cmd_empty() const noexcept
    {
        return cmd_queue_.empty();
    }

    bool WifiControlApi::publish_sample(const WifiNetSample& sample) noexcept
    {
        if(!sample_queue_.push(sample))
            return false;
        if(sample_wake_cb_ != nullptr)
            sample_wake_cb_(sample_wake_ctx_);
        return true;
    }

    void WifiControlApi::set_sample_wake_cb(WakeCallback cb, void* ctx) noexcept
    {
        sample_wake_cb_  = cb;
        sample_wake_ctx_ = ctx;
    }

    bool WifiControlApi::receive_sample(WifiNetSample& out) noexcept
    {
        return sample_queue_.pop(out);
    }

    bool WifiControlApi::sample_empty() const noexcept
    {
        return sample_queue_.empty();
    }
} // namespace app
