#include "page-manage.hh"
#include <new>

namespace
{
    // create() 用的静态存储: 不占系统堆, 只能存在一个实例
    alignas(ui::RootWindow) unsigned char g_window_storage[sizeof(ui::RootWindow)];
    ui::RootWindow* g_window = nullptr; // 全局根 (任意创建方式; 同一时刻只有一个)

    // 全局页面计数: 分配身份 id + 统计存活页面 (leak 检查)
    std::size_t g_page_serial = 0;
    std::size_t g_page_alive  = 0;

    // 存活页面登记表: 供按标记全局查找 (含二级/三级)
    ui::PageManage* g_pages[ui::kMaxLivePages] = {};

    void register_page(ui::PageManage* page)
    {
        for(ui::PageManage*& slot : g_pages)
            if(slot == nullptr)
            {
                slot = page;
                return;
            }
    }

    void unregister_page(ui::PageManage* page)
    {
        for(ui::PageManage*& slot : g_pages)
            if(slot == page)
                slot = nullptr;
    }
} // namespace

namespace ui
{
PageManage::PageManage(lv_obj_t* parent, bool visible)
    : id_(++g_page_serial)
{
    RootWindow* win = RootWindow::get();
    if(parent == nullptr)
    {
        // 一级页面: 只借用 root, 不建 root; 管理不到就不建界面
        if(win == nullptr || !win->attach_page(*this))
        {
            id_.reset();
            return;
        }
        parent_ = win->root();
    }
    else
        parent_ = parent;

    page_ = lv_obj_create(parent_);
    if(page_ == nullptr)
    {
        // 创建失败: 撤销登记, 别留一个无效页面占槽
        if(win != nullptr)
            win->detach_page(this);
        id_.reset();
        return;
    }

    ++g_page_alive;
    register_page(this);
    set_proportion(LV_PCT(100), LV_PCT(100));

    if(!visible)
        hide();
}

PageManage::PageManage(lv_obj_t* parent, int32_t width, int32_t height, bool visible)
    : PageManage(parent, visible)
{
    set_proportion(width, height);
}

PageManage::PageManage(lv_obj_t* parent, int32_t x, int32_t y, int32_t width, int32_t height, bool visible)
    : PageManage(parent, width, height, visible)
{
    set_position(x, y);
}

void PageManage::set_position(int32_t x, int32_t y) noexcept
{
    if(page_ != nullptr)
        lv_obj_set_pos(page_, x, y);
}

void PageManage::set_proportion(int32_t width, int32_t height) noexcept
{
    if(page_ != nullptr)
        lv_obj_set_size(page_, width, height);
}

PageManage::~PageManage()
{
    destroy();
}

void PageManage::destroy() noexcept
{
    if(page_ == nullptr)
        return;

    RootWindow* win = RootWindow::get();
    if(win != nullptr)
        win->detach_page(this);

    lv_obj_delete(page_);
    unregister_page(this);
    page_   = nullptr;
    parent_ = nullptr;
    id_.reset();
    --g_page_alive;
}

void PageManage::detach() noexcept
{
    if(page_ != nullptr)
        --g_page_alive;

    unregister_page(this);
    parent_ = nullptr;
    page_   = nullptr;
    id_.reset();
}

PageManage* PageManage::find(const void* tag) noexcept
{
    if(tag == nullptr)
        return nullptr;

    for(PageManage* page : g_pages)
        if((page != nullptr) && (page->tag_ == tag) && (page->page_ != nullptr))
            return page;
    return nullptr;
}

void PageManage::reparent(lv_obj_t* parent) noexcept
{
    if((page_ == nullptr) || (parent == nullptr) || (parent == parent_))
        return;

    lv_obj_set_parent(page_, parent);
    parent_ = parent;
}

std::size_t PageManage::live_count() noexcept
{
    return g_page_alive;
}

std::optional<std::size_t> PageManage::level() const noexcept
{
    if(page_ == nullptr)
        return std::nullopt;

    RootWindow* win = RootWindow::get();
    if(win == nullptr)
        return std::nullopt;

    lv_obj_t* root = win->root();
    lv_obj_t* obj  = page_;
    std::size_t depth = 0U;
    while((obj != nullptr) && (obj != root))
    {
        obj = lv_obj_get_parent(obj);
        ++depth;
    }

    if(obj != root)
        return std::nullopt; // 不在本窗口树里

    return depth; // 一级页 = 1
}

void PageManage::hide() noexcept
{
    if(page_ != nullptr)
        lv_obj_set_hidden(page_, true);
}

void PageManage::show() noexcept
{
    if(page_ != nullptr)
        lv_obj_set_hidden(page_, false);
}

RootWindow::RootWindow(lv_obj_t* parent)
    : root_(lv_obj_create((parent != nullptr) ? parent : lv_screen_active()))
{
    lv_obj_set_size(root_, LV_PCT(100), LV_PCT(100));
    g_window = this; // 构造即登记为全局根, 栈上实例也算
}

RootWindow::~RootWindow()
{
    // 页面对象挂在 root 下, 会随 root 一起删掉; 先解绑句柄, 免得 PageManage 析构再删一次
    for(PageManage* page : pages_)
        if(page != nullptr)
            page->detach();

    if(root_ != nullptr)
    {
        lv_obj_delete(root_);
        root_ = nullptr;
    }

    // 解除登记: 全局根回到空闲, PageManage() 之后不会再挂到死窗口上
    if(g_window == this)
        g_window = nullptr;
}

RootWindow* RootWindow::create(lv_obj_t* parent) noexcept
{
    if(g_window == nullptr)
        g_window = new (g_window_storage) RootWindow(parent);
    return g_window; // 已存在窗口(栈/堆/create)就直接复用那一个
}

RootWindow* RootWindow::get() noexcept
{
    return g_window;
}

bool RootWindow::attach_page(PageManage& page) noexcept
{
    // 无效页 / 已经登记过 / 这个句柄已经绑过页面对象 → 拒绝
    if(!page.get_id() || is_registered(&page) || page.get_page() != nullptr)
        return false;

    for(PageManage*& slot : pages_)
    {
        if(slot == nullptr)
        {
            slot = &page;
            return true;
        }
    }
    return false;
}

void RootWindow::detach_page(const PageManage* page) noexcept
{
    for(PageManage*& slot : pages_)
        if(slot == page)
            slot = nullptr;

    if(top_page_ == page)
        top_page_ = nullptr;
}

bool RootWindow::is_registered(const PageManage* page) const noexcept
{
    for(const PageManage* slot : pages_)
        if(slot != nullptr && slot->get_id() && slot->get_id() == page->get_id())
            return true;
    return false;
}

void RootWindow::destroy() noexcept
{
    // 只销毁静态存储里的那个; 栈/堆实例归调用方自己管
    if((g_window != nullptr) && (static_cast<void*>(g_window) == static_cast<void*>(g_window_storage)))
        g_window->~RootWindow(); // 析构里会清 g_window
}

bool RootWindow::set_top_page(PageManage& page) noexcept
{
    // 只接受本窗口登记过且页面有效的句柄
    if(!page.get_id() || !is_registered(&page) || page.get_page() == nullptr)
        return false;

    // 旧 top 只降级, 不隐藏
    if(top_page_ != nullptr && top_page_ != &page)
    {
        lv_obj_t* old_obj = top_page_->get_page();
        if(old_obj != nullptr)
            lv_obj_move_to_index(old_obj, 0);
    }

    top_page_ = &page;

    lv_obj_t* obj = page.get_page();
    lv_obj_set_hidden(obj, false);  // 新 top 一定显示
    lv_obj_move_to_index(obj, -1);  // 移到最顶层

    return true;
}

void RootWindow::remove_top_page(bool hide) noexcept
{
    if(top_page_ == nullptr)
        return;

    lv_obj_t* obj = top_page_->get_page();
    if(obj != nullptr)
    {
        lv_obj_move_to_index(obj, 0); // 降级到最底层

        if(hide)
            lv_obj_set_hidden(obj, true);
    }

    top_page_ = nullptr;
}

PageManage* RootWindow::get_top_page() const noexcept
{
    if(top_page_ == nullptr)
        return nullptr;
    return top_page_;
}

PageManage* RootWindow::get_page(std::size_t index) const noexcept
{
    if(index >= kMaxPageNum)
        return nullptr;
    return pages_[index];
}

PageManage* RootWindow::find(const void* tag) const noexcept
{
    return PageManage::find(tag);
}

bool RootWindow::is_has_top_page() const noexcept
{
    return top_page_ != nullptr;
}
} // namespace ui
