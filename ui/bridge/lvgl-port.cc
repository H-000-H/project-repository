/**
 * @file lvgl-port.cc
 * @author H-000-H
 * @brief LVGL 屏适配实现
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "lvgl-port.hh"
#include "compiler_compat.h"
#include "mini_time.h"
#include "status.h"
#include "system_log.h"

namespace ui
{
/* ---------------------------------------------------------------------------------------------------------------------------- */
LvglPort::LvglPort(const Config& config)
    : format_(format_info(config.color_format)),
      device_ptr_((config.device_label != nullptr) ? device_find_by_label(config.device_label) : nullptr),
      color_depth_(static_cast<std::uint8_t>(LV_COLOR_FORMAT_GET_BPP(config.color_format))),
      flush_timeout_ms_(config.flush_timeout_ms), occupy_((config.occupy == 0U) ? 1U : config.occupy),
      buffer_(config.buffer), buffer_alt_(config.buffer_alt), buffer_bytes_(config.buffer_bytes),
      lock_fn_(config.lock_fn), unlock_fn_(config.unlock_fn)
{
    if(color_depth_ == 0U)
        color_depth_ = 16U;
    if(!format_.valid)
    {
        MT_LOG_ERROR(kTag, "unsupported color format: %d", static_cast<int>(config.color_format));
        return;
    }
    if((buffer_ == nullptr) || (buffer_bytes_ == 0U))
    {
        MT_LOG_ERROR(kTag, "flush buffer not set (顶层先建静态数组再构造)");
        return;
    }
    MINI_IGNORE_RESULT(init());
}

LvglPort::~LvglPort()
{
    if(disp_ != nullptr)
    {
        lv_display_delete(disp_);
        disp_ = nullptr;
    }
    if(opened_ && (device_ptr_ != nullptr))
    {
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        opened_ = false;
    }
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void LvglPort::lock() noexcept
{
    if(lock_fn_ != nullptr)
        lock_fn_();
}

void LvglPort::unlock() noexcept
{
    if(unlock_fn_ != nullptr)
        unlock_fn_();
}

std::uint32_t LvglPort::handle() noexcept
{
    LockGuard guard(*this);
    return lv_timer_handler();
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
LvglPort::FormatInfo LvglPort::format_info(lv_color_format_t cf)
{
    FormatInfo info{};
    info.color_format = cf;
    switch(cf)
    {
        case LV_COLOR_FORMAT_RGB565:
        case LV_COLOR_FORMAT_RGB565_SWAPPED:
            info.bpp = static_cast<std::uint8_t>(LV_COLOR_FORMAT_GET_BPP(cf));
            info.driver_format = DISPLAY_FMT_RGB565;
            info.render_mode = LV_DISPLAY_RENDER_MODE_PARTIAL;
            info.valid = true;
            break;
        case LV_COLOR_FORMAT_I1:
        case LV_COLOR_FORMAT_A1:
            info.bpp = static_cast<std::uint8_t>(LV_COLOR_FORMAT_GET_BPP(cf));
            info.driver_format = DISPLAY_FMT_MONO_1BPP;
            info.render_mode = LV_DISPLAY_RENDER_MODE_FULL;
            info.valid = true;
            break;
        default:
            break;
    }
    return info;
}

bool LvglPort::set_window(std::uint16_t x1, std::uint16_t y1, std::uint16_t x2, std::uint16_t y2)
{
    if(x1 > x2)
    {
        const std::uint16_t t = x1;
        x1 = x2;
        x2 = t;
        MT_LOG_ERROR(kTag, "x1 > x2, swapped");
    }
    if(y1 > y2)
    {
        const std::uint16_t t = y1;
        y1 = y2;
        y2 = t;
        MT_LOG_ERROR(kTag, "y1 > y2, swapped");
    }

    const std::uint32_t w = static_cast<std::uint32_t>(x2) - x1 + 1U;
    const std::uint32_t h = static_cast<std::uint32_t>(y2) - y1 + 1U;
    if((w == 0U) || (h == 0U) || (w > 0xFFFFU) || (h > 0xFFFFU))
    {
        MT_LOG_ERROR(kTag, "bad window %ux%u", static_cast<unsigned>(w), static_cast<unsigned>(h));
        return false;
    }

    x_start_ = x1;
    y_start_ = y1;
    x_end_ = x2;
    y_end_ = y2;
    return true;
}

std::size_t LvglPort::capacity_bytes() const
{
    return ((static_cast<std::size_t>(width()) * height() * color_depth_) + 7U) / 8U;
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
int LvglPort::open_panel()
{
    if(opened_)
        return MINI_OK;
    if(device_ptr_ == nullptr)
    {
        MT_LOG_ERROR(kTag, "panel device is null (label 没查到)");
        return MINI_ERR_INVAL;
    }

    int ret = device_open(device_ptr_, nullptr);
    if(ret != MINI_OK)
    {
        MT_LOG_ERROR(kTag, "panel open failed: %d", ret);
        return ret;
    }

    display_info_arg info{};
    ret = device_ioctl(device_ptr_, DISPLAY_CMD_GET_INFO, &info, sizeof(info), 0);
    if(ret != MINI_OK)
    {
        MT_LOG_ERROR(kTag, "GET_INFO failed: %d", ret);
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        return ret;
    }
    if((info.format != format_.driver_format) || (info.width == 0U) || (info.height == 0U))
    {
        MT_LOG_ERROR(kTag, "panel not usable: fmt=%u %ux%u (port fmt=%u)", static_cast<unsigned>(info.format),
                     static_cast<unsigned>(info.width), static_cast<unsigned>(info.height),
                     static_cast<unsigned>(format_.driver_format));
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        return MINI_ERR_NOTSUPP;
    }

    /* 窗口真值源 = 驱动, 代码里不写分辨率 */
    if(!set_window(0U, 0U, static_cast<std::uint16_t>(info.width - 1U), static_cast<std::uint16_t>(info.height - 1U)))
    {
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        return MINI_ERR_INVAL;
    }

    opened_ = true;
    MT_LOG_INFO(kTag, "panel %ux%u opened", static_cast<unsigned>(width()), static_cast<unsigned>(height()));
    return MINI_OK;
}

std::uint32_t LvglPort::slice_bytes() const
{
    const std::size_t raw =
        (format_.render_mode == LV_DISPLAY_RENDER_MODE_FULL) ? capacity_bytes() : (capacity_bytes() / occupy_);
    const std::size_t per = (raw + 3U) & ~static_cast<std::size_t>(3U);

    if(per == 0U)
    {
        MT_LOG_ERROR(kTag, "bad window: slice=0 (window %ux%u)", static_cast<unsigned>(width()),
                     static_cast<unsigned>(height()));
        return 0U;
    }

    if(per > buffer_bytes_)
    {
        if(format_.render_mode == LV_DISPLAY_RENDER_MODE_FULL)
        {
            MT_LOG_ERROR(kTag, "FULL render needs %uB, buffer=%uB", static_cast<unsigned>(per),
                         static_cast<unsigned>(buffer_bytes_));
            return 0U;
        }
        MT_LOG_WARN(kTag, "slice %uB over buffer %uB (occupy=%u), clamped: 刷屏会变慢", static_cast<unsigned>(per),
                    static_cast<unsigned>(buffer_bytes_), static_cast<unsigned>(occupy_));
        return buffer_bytes_;
    }
    return static_cast<std::uint32_t>(per);
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
void LvglPort::flush_entry(lv_display_t* display, const lv_area_t* area, std::uint8_t* px_map)
{
    auto* self = static_cast<LvglPort*>(lv_display_get_user_data(display));
    if(self == nullptr)
        MT_LOG_ERROR(kTag, "flush: display 没有绑定 LvglPort");
    else
        MINI_IGNORE_RESULT(self->flush_frame(display, area, px_map));
    lv_display_flush_ready(display);
}

int LvglPort::flush_frame(lv_display_t* display, const lv_area_t* area, std::uint8_t* px_map)
{
    (void)display;

    arg_ = {};
    /* 屏内坐标 → 面板绝对坐标 */
    arg_.x = static_cast<std::int16_t>(x_start_ + area->x1);
    arg_.y = static_cast<std::int16_t>(y_start_ + area->y1);
    arg_.w = static_cast<std::int16_t>(area->x2 - area->x1 + 1);
    arg_.h = static_cast<std::int16_t>(area->y2 - area->y1 + 1);
    arg_.format = format_.driver_format;
    arg_.data = px_map;

    const int ret = device_ioctl(device_ptr_, DISPLAY_CMD_FLUSH, &arg_, sizeof(arg_), flush_timeout_ms_);
    if(ret != MINI_OK)
    {
        MT_LOG_ERROR(kTag, "flush %d,%d %dx%d failed: %d", static_cast<int>(arg_.x), static_cast<int>(arg_.y),
                     static_cast<int>(arg_.w), static_cast<int>(arg_.h), ret);
    }
    return ret;
}

/* ---------------------------------------------------------------------------------------------------------------------------- */
int LvglPort::init()
{
    if(disp_ != nullptr)
        return MINI_OK;

    const int ret = open_panel();
    if(ret != MINI_OK)
        return ret;

    const std::uint32_t slice = slice_bytes();
    if(slice == 0U)
    {
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        opened_ = false;
        return MINI_ERR_NOTSUPP;
    }
    slice_bytes_ = slice;

    if(!lv_is_initialized())
    {
        lv_init();
        lv_tick_set_cb(mini_time_ms);
    }

    disp_ = lv_display_create(static_cast<std::int32_t>(width()), static_cast<std::int32_t>(height()));
    if(disp_ == nullptr)
    {
        MT_LOG_ERROR(kTag, "lv_display_create failed (LV_MEM_SIZE 不够?)");
        MINI_IGNORE_RESULT(device_close(device_ptr_));
        opened_ = false;
        return MINI_ERR_NOMEM;
    }

    lv_display_set_user_data(disp_, this);
    lv_display_set_color_format(disp_, format_.color_format);
    lv_display_set_flush_cb(disp_, flush_entry);
    lv_display_set_buffers(disp_, buffer_, buffer_alt_, slice, format_.render_mode);
    if(lv_display_get_default() == nullptr)
        lv_display_set_default(disp_);

    MT_LOG_INFO(kTag, "display ready: %ux%u fmt=%u slice=%uB%s", static_cast<unsigned>(width()),
                static_cast<unsigned>(height()), static_cast<unsigned>(format_.driver_format),
                static_cast<unsigned>(slice), (buffer_alt_ != nullptr) ? " x2" : "");
    return MINI_OK;
}

int LvglPort::apply_window(std::uint16_t x1, std::uint16_t y1, std::uint16_t x2, std::uint16_t y2)
{
    if(!set_window(x1, y1, x2, y2))
        return MINI_ERR_INVAL;

    const std::uint32_t slice = slice_bytes();
    if(slice == 0U)
        return MINI_ERR_NOTSUPP;
    slice_bytes_ = slice;

    if(disp_ == nullptr)
        return MINI_OK;

    lv_display_set_resolution(disp_, static_cast<std::int32_t>(width()), static_cast<std::int32_t>(height()));
    lv_display_set_buffers(disp_, buffer_, buffer_alt_, slice, format_.render_mode);
    lv_obj_invalidate(lv_display_get_screen_active(disp_)); /* 新分辨率下让 LVGL 重排 root */

    MT_LOG_INFO(kTag, "window -> %ux%u slice=%uB", static_cast<unsigned>(width()), static_cast<unsigned>(height()),
                static_cast<unsigned>(slice));
    return MINI_OK;
}
} // namespace ui
