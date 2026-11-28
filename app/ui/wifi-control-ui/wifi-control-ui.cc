#include "wifi-control-ui.hh"
#include "ui-theme.hh"

namespace
{
    constexpr const char* mode_text(app::WifiWorkMode mode) noexcept
    {
        switch(mode)
        {
            case app::WifiWorkMode::Sta:
                return "STA";
            case app::WifiWorkMode::Ap:
                return "AP";
            case app::WifiWorkMode::StaAp:
            default:
                return "STA+AP";
        }
    }
} // namespace

namespace app
{
    WifiControlUi::WifiControlUi(WifiControlApi& api)
        : api_(api),
          page_(*this, nullptr, false),
          layout_(ui::Region::TopBar | ui::Region::Content | ui::Region::Footer,
                  page_.get_page(),
                  ui::PageLayout::LayoutMode::LeftNavTopTabs)
    {
        auto* theme = ui::Theme::get();
        if(!theme || !page_.is_valid() || !layout_.is_built())
            return;

        theme->style_page_container(page_.get_page());

        /* ---------------- 1. TopBar: 标题 + 状态点 + 信号徽章 ---------------- */
        lv_obj_t* top_bar = layout_.top_bar_slot();
        theme->style_nav_bar(top_bar);
        lv_obj_set_flex_flow(top_bar, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(top_bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        status_dot_ = lv_obj_create(top_bar);
        theme->style_status_dot(status_dot_, ui::SemanticTone::Muted, 8);

        lv_obj_t* title = lv_label_create(top_bar);
        lv_label_set_text(title, "WiFi");
        lv_obj_add_style(title, &theme->style_title(), 0);
        lv_obj_set_flex_grow(title, 1);

        status_badge_ = lv_label_create(top_bar);
        theme->style_badge(status_badge_, ui::SemanticTone::Secondary);
        lv_label_set_text(status_badge_, "Init");

        /* ---------------- Content: 开关控制卡 + 网络信号折线图卡 ---------------- */
        lv_obj_t* content = layout_.content_slot();
        lv_obj_set_scrollable(content, true);

        //  WLAN 开关与运行信息卡片
        lv_obj_t* ctrl_card = lv_obj_create(content);
        lv_obj_set_width(ctrl_card, LV_PCT(100));
        lv_obj_set_height(ctrl_card, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(ctrl_card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* row = lv_obj_create(ctrl_card);
        theme->style_list_row(row, /*with_divider=*/true);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* lbl = lv_label_create(row);
        lv_label_set_text(lbl, "WLAN");
        lv_obj_set_flex_grow(lbl, 1);

        wlan_switch_ = lv_switch_create(row);
        lv_obj_add_state(wlan_switch_, LV_STATE_CHECKED);
        lv_obj_add_event_cb(wlan_switch_, &WifiControlUi::switch_event_cb, LV_EVENT_VALUE_CHANGED, this);

        meta_label_ = lv_label_create(ctrl_card);
        lv_obj_add_style(meta_label_, &theme->style_caption(), 0);
        lv_label_set_text(meta_label_, "STA+AP  CH 1  AP: 0");

        //  WiFi 网络信号折线图卡片
        lv_obj_t* chart_card = lv_obj_create(content);
        lv_obj_set_width(chart_card, LV_PCT(100));
        lv_obj_set_flex_grow(chart_card, 1);
        lv_obj_set_style_min_height(chart_card, 96, 0);
        lv_obj_set_flex_flow(chart_card, LV_FLEX_FLOW_COLUMN);

        lv_obj_t* chart_hdr = lv_obj_create(chart_card);
        lv_obj_remove_style_all(chart_hdr);
        lv_obj_set_width(chart_hdr, LV_PCT(100));
        lv_obj_set_height(chart_hdr, LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(chart_hdr, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(chart_hdr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t* chart_title = lv_label_create(chart_hdr);
        lv_obj_add_style(chart_title, &theme->style_subtitle(), 0);
        lv_label_set_text(chart_title, "Signal");

        chart_val_lbl_ = lv_label_create(chart_hdr);
        lv_obj_add_style(chart_val_lbl_, &theme->style_caption(), 0);
        lv_label_set_text(chart_val_lbl_, "--%");

        net_chart_ = lv_chart_create(chart_card);
        lv_obj_set_width(net_chart_, LV_PCT(100));
        lv_obj_set_flex_grow(net_chart_, 1);
        lv_obj_set_style_min_height(net_chart_, 60, 0);
        lv_chart_set_type(net_chart_, LV_CHART_TYPE_LINE);
        lv_chart_set_update_mode(net_chart_, LV_CHART_UPDATE_MODE_SHIFT);
        lv_chart_set_point_count(net_chart_, kWifiChartPointCount);
        lv_chart_set_axis_range(net_chart_, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
        lv_chart_set_div_line_count(net_chart_, 4U, 5U);

        signal_series_ = lv_chart_add_series(net_chart_,
                                             lv_color_hex(theme->palette().accent),
                                             LV_CHART_AXIS_PRIMARY_Y);
        if(signal_series_ != nullptr)
            lv_chart_set_all_values(net_chart_, signal_series_, LV_CHART_POINT_NONE);

        /* ----------------  Footer: 重连按钮 ---------------- */
        lv_obj_t* footer = layout_.footer_slot();
        lv_obj_t* reconnect_btn = lv_button_create(footer);
        theme->style_button_tinted(reconnect_btn);
        lv_obj_add_event_cb(reconnect_btn, &WifiControlUi::reconnect_event_cb, LV_EVENT_CLICKED, this);

        lv_obj_t* btn_lbl = lv_label_create(reconnect_btn);
        lv_label_set_text(btn_lbl, "Reconnect");

        // 定时消费 WiFi 线程上报的网络采样并刷新折线图
        poll_timer_ = lv_timer_create(&WifiControlUi::poll_timer_cb, kWifiUiPollPeriodMs, this);
    }

    WifiControlUi::~WifiControlUi()
    {
        if(poll_timer_ != nullptr)
        {
            lv_timer_delete(poll_timer_);
            poll_timer_ = nullptr;
        }
    }

    void WifiControlUi::poll_samples()
    {
        WifiNetSample sample{};
        while(api_.receive_sample(sample))
            apply_sample(sample);
    }

    void WifiControlUi::apply_sample(const WifiNetSample& sample)
    {
        auto* theme = ui::Theme::get();

        // 同步开关状态 (加守卫避免回环触发 send_cmd)
        if(wlan_switch_ != nullptr)
        {
            syncing_switch_ = true;
            if(sample.enabled)
                lv_obj_add_state(wlan_switch_, LV_STATE_CHECKED);
            else
                lv_obj_remove_state(wlan_switch_, LV_STATE_CHECKED);
            syncing_switch_ = false;
        }

        // 更新状态点与徽章颜色
        ui::SemanticTone tone = ui::SemanticTone::Muted;
        if(!sample.enabled)
            tone = ui::SemanticTone::Muted;
        else if(!sample.sta_connected)
            tone = ui::SemanticTone::Warning;
        else if(sample.signal_quality >= 60U)
            tone = ui::SemanticTone::Success;
        else if(sample.signal_quality >= 30U)
            tone = ui::SemanticTone::Warning;
        else
            tone = ui::SemanticTone::Danger;

        if((theme != nullptr) && (status_dot_ != nullptr))
            theme->style_status_dot(status_dot_, tone, 8);

        if(status_badge_ != nullptr)
        {
            if(theme != nullptr)
                theme->style_badge(status_badge_, tone);

            if(!sample.enabled)
                lv_label_set_text(status_badge_, "Off");
            else if(sample.sta_connected)
                lv_label_set_text_fmt(status_badge_, "%d dBm", static_cast<int>(sample.rssi_dbm));
            else
                lv_label_set_text(status_badge_, "Wait");
        }

        if(meta_label_ != nullptr)
        {
            lv_label_set_text_fmt(meta_label_, "%s  CH %u  AP: %u",
                                  mode_text(sample.mode),
                                  static_cast<unsigned>(sample.channel),
                                  static_cast<unsigned>(sample.ap_clients));
        }

        if(chart_val_lbl_ != nullptr)
        {
            if(sample.enabled && sample.sta_connected)
                lv_label_set_text_fmt(chart_val_lbl_, "%u%%", static_cast<unsigned>(sample.signal_quality));
            else if(!sample.enabled)
                lv_label_set_text(chart_val_lbl_, "Off");
            else
                lv_label_set_text(chart_val_lbl_, "0%");
        }

        // 推进折线图采样点 (断开/关闭时记 0, 连上时记 0..100 信号质量)
        if((net_chart_ != nullptr) && (signal_series_ != nullptr))
        {
            if(theme != nullptr)
            {
                const std::uint32_t line_hex =
                    (sample.enabled && sample.sta_connected)
                        ? ui::tone_hex(theme->palette(), tone)
                        : theme->palette().text_tertiary;
                lv_chart_set_series_color(net_chart_, signal_series_, lv_color_hex(line_hex));
            }
            const std::int32_t y = (sample.enabled && sample.sta_connected)
                                       ? static_cast<std::int32_t>(sample.signal_quality)
                                       : 0;
            lv_chart_set_next_value(net_chart_, signal_series_, y);
        }
    }

    void WifiControlUi::switch_event_cb(lv_event_t* e)
    {
        auto* self = static_cast<WifiControlUi*>(lv_event_get_user_data(e));
        if((self == nullptr) || self->syncing_switch_)
            return;

        auto* sw = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const bool enabled = lv_obj_has_state(sw, LV_STATE_CHECKED);
        (void)self->api_.set_enabled(enabled);
    }

    void WifiControlUi::reconnect_event_cb(lv_event_t* e)
    {
        auto* self = static_cast<WifiControlUi*>(lv_event_get_user_data(e));
        if(self == nullptr)
            return;
        (void)self->api_.reconnect();
    }

    void WifiControlUi::poll_timer_cb(lv_timer_t* timer)
    {
        auto* self = static_cast<WifiControlUi*>(lv_timer_get_user_data(timer));
        if(self != nullptr)
            self->poll_samples();
    }

    ui::PageLayout& WifiControlUi::layout() noexcept { return layout_; }

    ui::PageManage& WifiControlUi::page() noexcept { return page_; }
} // namespace app
