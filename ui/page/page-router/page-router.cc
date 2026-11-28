#include "page-router.hh"

namespace ui
{
PageRouter::PageRouter(lv_obj_t* parent)
    : parent_(parent)
{
    if(parent_ == nullptr)
    {
        RootWindow* win = RootWindow::get();
        parent_ = (win != nullptr) ? win->root() : nullptr;
    }
}

PageRouter::~PageRouter() = default; // 借用语义: 不碰 LVGL, 页面归调用方

bool PageRouter::push(PageManage& page)
{
    // 栈满 / 页面无效 / 已在栈里 → 拒绝; 不限制页面原来挂在哪一层
    if((depth_ >= kMaxPageStack) || !page.get_id() || (page.get_page() == nullptr) || contains(&page))
        return false;
    if(parent_ == nullptr)
        return false;

    // 跨层跳转: 挂载点不同的页先搬到本 router 的父节点下
    if(page.get_parent() != parent_)
        page.reparent(parent_);

    // 先把当前页藏起来, 再挂新页
    if(depth_ > 0U)
        pages_[depth_ - 1U]->hide();

    lv_obj_move_to_index(page.get_page(), -1); // 新页移到最顶层
    page.show();
    pages_[depth_++] = &page;
    return true;
}

bool PageRouter::pop()
{
    if(depth_ == 0U)
        return false;

    --depth_;
    PageManage* top = pages_[depth_];
    pages_[depth_] = nullptr;

    // 页面可能已被调用方 destroy(): 无效就只出栈, 不碰 LVGL
    if(top->get_id() && (top->get_page() != nullptr))
        top->hide();

    // 恢复上一页并置顶
    if(depth_ > 0U)
    {
        PageManage* prev = pages_[depth_ - 1U];
        if(prev->get_id() && (prev->get_page() != nullptr))
        {
            prev->show();
            lv_obj_move_to_index(prev->get_page(), -1);
        }
    }

    return true;
}

bool PageRouter::pop_destroy()
{
    if(depth_ == 0U)
        return false;

    --depth_;
    PageManage* top = pages_[depth_];
    pages_[depth_] = nullptr;

    // 删页面树 + 清句柄 (页面已被外面销毁时是空操作)
    top->destroy();

    // 恢复上一页并置顶
    if(depth_ > 0U)
    {
        PageManage* prev = pages_[depth_ - 1U];
        if(prev->get_id() && (prev->get_page() != nullptr))
        {
            prev->show();
            lv_obj_move_to_index(prev->get_page(), -1);
        }
    }

    return true;
}

bool PageRouter::replace(PageManage& page)
{
    if((depth_ == 0U) || !page.get_id() || (page.get_page() == nullptr))
        return false;
    if(parent_ == nullptr)
        return false;

    if(page.get_parent() != parent_)
        page.reparent(parent_);

    PageManage* old = pages_[depth_ - 1U];
    if((old != &page) && contains(&page))
        return false; // 新页已经在栈里 (非栈顶), 会形成重复

    if(old->get_id() && (old->get_page() != nullptr))
        old->hide();

    lv_obj_move_to_index(page.get_page(), -1);
    page.show();
    pages_[depth_ - 1U] = &page;
    return true;
}

void PageRouter::clear()
{
    while(depth_ > 0U)
        pop();
}

PageManage* PageRouter::at(std::size_t level) const
{
    // 只读: 越过栈顶就返回空, 不做任何栈操作
    if(level >= depth_)
        return nullptr;
    return pages_[depth_ - 1U - level];
}

bool PageRouter::contains(const PageManage* page) const
{
    for(std::size_t i = 0U; i < depth_; ++i)
        if((pages_[i] != nullptr) && pages_[i]->get_id() && (pages_[i]->get_id() == page->get_id()))
            return true;
    return false;
}
} // namespace ui
