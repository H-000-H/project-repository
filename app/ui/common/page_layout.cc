/**
 * @file page_layout.cc
 * @author H-000-H
 * @brief PageLayout 布局实现 (只建树, 不管生命周期)
 * @copyright SPDX-License-Identifier: Apache-2.0
 */
#include "page_layout.hh"

namespace ui
{
// 创建一个干净的透明容器：去掉默认样式、禁掉滚动，只当排版盒子用
static lv_obj_t* make_pane(lv_obj_t* parent)
{
    lv_obj_t* pane = lv_obj_create(parent);
    lv_obj_remove_style_all(pane);
    lv_obj_set_scrollable(pane, false);
    lv_obj_set_style_pad_row(pane, kLayoutGap, 0);
    lv_obj_set_style_pad_column(pane, kLayoutGap, 0);
    return pane;
}

PageLayout::PageLayout(const Config& config, lv_obj_t* parent)
    : regions_(config.regions), layout_mode_(config.mode), own_widgets_(config.own_widgets)
{
    // 没有挂载点就不建树; 树归 parent, 本类不拥有
    if(parent == nullptr)
    {
        this->regions_ = Region::None;
        return;
    }

    /* 嵌套关系：
     *   root_(TopBar + main_pane_) -> main_pane_(PrimaryNav + workspace_)
     *   -> workspace_(SecondaryNav + body_pane_) -> body_pane_(Content + Footer)
     */
    this->root_ = make_pane(parent);
    lv_obj_set_flex_flow(this->root_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(this->root_, kLayoutPad, 0);
    lv_obj_set_size(this->root_, LV_PCT(100), LV_PCT(100));

    if(this->has(Region::TopBar))
        this->top_bar_ = make_pane(this->root_);

    this->main_pane_ = make_pane(this->root_);
    lv_obj_set_flex_grow(this->main_pane_, 1);

    if(this->has(Region::PrimaryNav))
        this->primary_nav_ = make_pane(this->main_pane_);

    this->workspace_ = make_pane(this->main_pane_);
    lv_obj_set_flex_grow(this->workspace_, 1);

    if(this->has(Region::SecondaryNav))
        this->secondary_nav_ = make_pane(this->workspace_);

    this->body_pane_ = make_pane(this->workspace_);
    lv_obj_set_flex_grow(this->body_pane_, 1);

    if(this->has(Region::Content))
    {
        this->content_ = make_pane(this->body_pane_);
        lv_obj_set_flex_grow(this->content_, 1);
    }

    if(this->has(Region::Footer))
        this->footer_ = make_pane(this->body_pane_);

    /* 先全藏起来，谁被 *_slot() 取用再亮谁；LVGL Flex 会自动跳过隐藏节点 */
    if(this->top_bar_ != nullptr)
        lv_obj_set_hidden(this->top_bar_, true);
    if(this->primary_nav_ != nullptr)
        lv_obj_set_hidden(this->primary_nav_, true);
    if(this->secondary_nav_ != nullptr)
        lv_obj_set_hidden(this->secondary_nav_, true);
    if(this->content_ != nullptr)
        lv_obj_set_hidden(this->content_, true);
    if(this->footer_ != nullptr)
        lv_obj_set_hidden(this->footer_, true);

    this->rebuild_layout();
}

PageLayout::PageLayout(Region regions, lv_obj_t* parent, LayoutMode mode)
    : PageLayout(Config{regions, mode, true}, parent)
{
}

PageLayout::PageLayout(lv_obj_t* parent, LayoutMode mode)
    : PageLayout(Config{Region::All, mode, true}, parent)
{
}

void PageLayout::set_layout_mode(LayoutMode mode)
{
    if(this->layout_mode_ == mode)
        return;
    this->layout_mode_ = mode;

    if(this->root_ != nullptr)
        this->rebuild_layout();
}

void PageLayout::rebuild_layout()
{
    if(this->root_ == nullptr)
        return;

    const bool left_nav  = (this->layout_mode_ == LayoutMode::LeftNavTopTabs);
    const bool right_nav = (this->layout_mode_ == LayoutMode::PrimaryRight);
    const bool side_nav  = left_nav || right_nav;

    /* 切模式只动 Flex 方向和交叉轴尺寸：主轴交给 flex_grow 分，交叉轴必须给 100% 才撑满 */
    lv_obj_set_flex_flow(this->root_, LV_FLEX_FLOW_COLUMN);

    if(this->top_bar_ != nullptr)
        lv_obj_set_size(this->top_bar_, LV_PCT(100), LV_SIZE_CONTENT);

    lv_obj_set_flex_flow(this->main_pane_, side_nav ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(this->main_pane_, LV_PCT(100), LV_SIZE_CONTENT);

    if(this->primary_nav_ != nullptr)
    {
        lv_obj_set_flex_flow(this->primary_nav_, side_nav ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
        lv_obj_set_size(this->primary_nav_,
                        side_nav ? LV_SIZE_CONTENT : LV_PCT(100),
                        side_nav ? LV_PCT(100) : LV_SIZE_CONTENT);

        /* 右侧主导航时把 primary_nav_ 排到 workspace_ 之后，其余模式放回前面 */
        const std::int32_t want = right_nav ? 1 : 0;
        if(lv_obj_get_index(this->primary_nav_) != want)
            lv_obj_move_to_index(this->primary_nav_, want);
    }

    lv_obj_set_flex_flow(this->workspace_, side_nav ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW);
    lv_obj_set_size(this->workspace_,
                    side_nav ? LV_SIZE_CONTENT : LV_PCT(100),
                    side_nav ? LV_PCT(100) : LV_SIZE_CONTENT);

    if(this->secondary_nav_ != nullptr)
    {
        lv_obj_set_flex_flow(this->secondary_nav_, side_nav ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(this->secondary_nav_,
                        side_nav ? LV_PCT(100) : LV_SIZE_CONTENT,
                        side_nav ? LV_SIZE_CONTENT : LV_PCT(100));
    }

    lv_obj_set_flex_flow(this->body_pane_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(this->body_pane_,
                    side_nav ? LV_PCT(100) : LV_SIZE_CONTENT,
                    side_nav ? LV_SIZE_CONTENT : LV_PCT(100));

    if(this->content_ != nullptr)
    {
        lv_obj_set_flex_flow(this->content_, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_size(this->content_, LV_PCT(100), LV_SIZE_CONTENT);
    }

    if(this->footer_ != nullptr)
    {
        lv_obj_set_flex_flow(this->footer_, LV_FLEX_FLOW_ROW);
        lv_obj_set_size(this->footer_, LV_PCT(100), LV_SIZE_CONTENT);
    }
}

lv_obj_t* PageLayout::region_obj(Region region) const
{
    switch(region)
    {
    case Region::TopBar:
        return this->top_bar_;
    case Region::PrimaryNav:
        return this->primary_nav_;
    case Region::SecondaryNav:
        return this->secondary_nav_;
    case Region::Content:
        return this->content_;
    case Region::Footer:
        return this->footer_;
    default:
        return nullptr;
    }
}

void PageLayout::set_region_visible(Region region, bool visible)
{
    lv_obj_t* obj = this->region_obj(region);
    if(obj == nullptr)
        return;
    lv_obj_set_hidden(obj, !visible);
}

void PageLayout::replace_widget(lv_obj_t*& slot, lv_obj_t* region, lv_obj_t* w, bool grow)
{
    if(region == nullptr)
        return; /* 区域未启用: 忽略, 控件仍归调用方所有 */

    if(slot == w)
    {
        if(slot != nullptr)
            lv_obj_set_hidden(region, false);
        return;
    }

    /* 换下来的旧控件: 归属由 Config::own_widgets 决定 */
    if(slot != nullptr)
    {
        lv_obj_t* old = slot;
        slot = nullptr;

        if(this->own_widgets_)
            lv_obj_delete(old);
        else
        {
            // 交还页面: 挂成布局根的兄弟节点, 跟随页面显隐, 由页面负责回收
            lv_obj_t* page = lv_obj_get_parent(this->root_);
            if(page != nullptr)
                lv_obj_set_parent(old, page);
        }
    }

    if(w == nullptr)
    {
        lv_obj_set_hidden(region, true); /* 清空即隐藏, 空间让给相邻区域 */
        return;
    }

    if(lv_obj_get_parent(w) != region)
        lv_obj_set_parent(w, region); // 重挂到区域容器下
    slot = w;
    lv_obj_set_flex_grow(w, grow ? 1 : 0);
    lv_obj_set_hidden(region, false);
}

void PageLayout::set_top_bar_widget(lv_obj_t* w)
{
    this->replace_widget(this->top_bar_widget_, this->top_bar_, w, false);
}

void PageLayout::set_primary_nav_widget(lv_obj_t* w)
{
    this->replace_widget(this->primary_nav_widget_, this->primary_nav_, w, false);
}

void PageLayout::set_secondary_nav_widget(lv_obj_t* w)
{
    this->replace_widget(this->secondary_nav_widget_, this->secondary_nav_, w, false);
}

void PageLayout::set_content_widget(lv_obj_t* w)
{
    this->replace_widget(this->content_widget_, this->content_, w, true);
}

void PageLayout::set_footer_widget(lv_obj_t* w)
{
    this->replace_widget(this->footer_widget_, this->footer_, w, false);
}
} // namespace ui
