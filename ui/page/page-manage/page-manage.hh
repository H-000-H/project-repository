#pragma once
#include "lvgl.h"
#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>

namespace ui
{
    /*
     * 页面树 (root 是全局节点, PageManage 只借用, 不拥有)
     *
     *  root                          ← 全局根: 由 RootWindow 持有
     *  ├── page1                     ← 一级页面: PageManage 建/删/显隐
     *  │   ├── widget1               ← 二级控件: 页面自己管
     *  │   ├── widget2
     *  │   └── inner-page            ← 页面内子页
     *  │       ├── widget1
     *  │       └── inner-inner-page
     *  │           └── widget
     *  ├── page2
     *  │   ├── widget1
     *  │   └── inner-page
     *  ├── page3
     *  │   └── widget1
     *  └── page4
     *
     *  归属: 一级 = PageManage; 二级及更深 = 各自父节点递归回收
     */

    // 一级页槽位上限 (可复用; 二级/三级页不计)
    inline constexpr std::size_t kMaxPageNum = 2U;

    // 全局查找表容量 (含二级/三级, 超出部分 find 不到)
    inline constexpr std::size_t kMaxLivePages = 8U;

    // 页面类型标记: 每种类型地址唯一, 无需枚举
    // 用法: page.set_tag<SettingPage>(); RootWindow::get()->find(PageManage::tag<SettingPage>());
    template <class T>
    struct PageTag
    {
        inline static constexpr char kTag[2] = {0, 0};
    };

    class PageManage
    {
    public:
        /**
         * @brief 建页并铺满父节点
         * @param parent  nullptr = 挂全局根 (一级页, 占 RootWindow 槽位); 否则挂该节点下
         * @param visible false = 建好即隐藏
         * @note 一级页要求 RootWindow 存在且有空槽, 否则不建界面 (page_ = nullptr)
         */
        explicit PageManage(lv_obj_t* parent = nullptr, bool visible = true);

        // 建页并指定大小
        PageManage(lv_obj_t* parent, int32_t width, int32_t height, bool visible = true);

        // 建页并指定位置和大小
        PageManage(lv_obj_t* parent, int32_t x, int32_t y, int32_t width, int32_t height, bool visible = true);

        /**
         * @brief 建页并把类型识别接进构造 (自动 set_tag<T>)
         * @param type 只用于推导页面类型 (对象/指针/引用均可, 值不读)
         * @code PageManage page(SettingPage{}, nullptr);
         *       PageManage page(*this, nullptr);
         * @note 之后可用 RootWindow::get()->find(PageManage::tag<SettingPage>()) 找到
         */
        template <typename T = char>
        PageManage(const T& type, lv_obj_t* parent = nullptr, bool visible = true)
            : PageManage(parent, visible)
        {
            (void)type; // 只取类型
            set_tag<std::remove_pointer_t<std::decay_t<T>>>();
        }

        // 指定大小 + 类型识别
        template <typename T>
        PageManage(const T& type, lv_obj_t* parent, int32_t width, int32_t height, bool visible = true)
            : PageManage(parent, width, height, visible)
        {
            (void)type;
            set_tag<std::remove_pointer_t<std::decay_t<T>>>();
        }

        // 指定位置和大小 + 类型识别
        template <typename T>
        PageManage(const T& type, lv_obj_t* parent, int32_t x, int32_t y, int32_t width, int32_t height,
                   bool visible = true)
            : PageManage(parent, x, y, width, height, visible)
        {
            (void)type;
            set_tag<std::remove_pointer_t<std::decay_t<T>>>();
        }

        // 设置位置
        void set_position(int32_t x, int32_t y) noexcept;

        // 设置尺寸 (LV_PCT(x) 或像素)
        void set_proportion(int32_t width, int32_t height) noexcept;

        // 析构: 删除本页及整棵子树 (已随 root 回收时不会重复删)
        ~PageManage();

        // 立即销毁页面并摘除登记; 可重复调用
        void destroy() noexcept;

        // 只解绑句柄不删对象 (由 RootWindow 在 root 回收时调用)
        void detach() noexcept;

        // 页面是否创建成功
        bool is_valid() const noexcept { return page_ != nullptr; }

        // 标记本页类型
        template <class T>
        void set_tag() noexcept { tag_ = PageManage::tag<T>(); }

        // 取类型标记 (不要求页面存在)
        template <class T>
        static const void* tag() noexcept { return &PageTag<T>::kTag; }

        // 本页标记 (未标记 = nullptr)
        const void* get_tag() const noexcept { return tag_; }

        // 全局按标记查找存活页面 (含二级/三级)
        static PageManage* find(const void* tag) noexcept;

        // 改挂到新父节点 (router 跨层跳转用); 只搬 lv_obj, 不改所有权
        void reparent(lv_obj_t* parent) noexcept;

        // 本页身份 id (空 = 未创建/已销毁)
        std::optional<std::size_t> get_id() const noexcept { return id_; }

        // 页面层级: 1 = 一级页; 空 = 无效/不在本窗口树
        std::optional<std::size_t> level() const noexcept;

        // 当前存活页面数 (含二级/三级), 用于漏删检查
        static std::size_t live_count() noexcept;

        PageManage(const PageManage&) = delete;
        PageManage& operator=(const PageManage&) = delete;

        lv_obj_t* get_parent() const noexcept { return parent_; }
        lv_obj_t* get_page() const noexcept { return page_; }

        void hide() noexcept;
        void show() noexcept;
    private:
        std::optional<std::size_t> id_;               // 身份 id (空 = 无效)
        const void*                tag_    = nullptr; // 类型标记
        lv_obj_t*                  parent_ = nullptr; // 父节点 (非拥有)
        lv_obj_t*                  page_   = nullptr; // 本页面 (拥有)
    };

    /**
     * @brief UI 主窗口: 拥有全局根, 生命周期同屏幕
     * @note 局部对象 / create() 静态存储 / new 均可; 析构会删整棵 UI 树 (需在 LVGL deinit 之前)
     */
    class RootWindow
    {
    public:
        // parent = nullptr 用当前活动屏幕; 构造即登记为全局根 (同一时刻只应有一个)
        explicit RootWindow(lv_obj_t* parent = nullptr);
        ~RootWindow();

        RootWindow(const RootWindow&) = delete;
        RootWindow& operator=(const RootWindow&) = delete;

        // 静态存储 + placement new 创建; 与 destroy() 配对
        static RootWindow* create(lv_obj_t* parent = nullptr) noexcept;

        // 取当前活着的全局根 (没有 = nullptr)
        static RootWindow* get() noexcept;

        // 销毁 create() 建的实例 (栈/堆实例不受影响)
        static void destroy() noexcept;

        // 全局根节点
        lv_obj_t* root() const noexcept { return root_; }

        // 登记一级页到空槽 (非拥有)
        bool attach_page(PageManage& page) noexcept;

        // 从登记表摘除页面 (若是 top 一并清掉)
        void detach_page(const PageManage* page) noexcept;

        // 设为当前 top: 旧 top 只降级, 新 top 取消隐藏并置顶
        bool set_top_page(PageManage& page) noexcept;

        // 移除 top: 当前 top 降级到最底层, hide = 是否顺带隐藏
        void remove_top_page(bool hide = false) noexcept;

        // 当前 top (没有 = nullptr)
        PageManage* get_top_page() const noexcept;

        // 指定槽位的一级页 (越界/空槽 = nullptr)
        PageManage* get_page(std::size_t index) const noexcept;

        // 全局按标记找页面 (含二级/三级)
        PageManage* find(const void* tag) const noexcept;

        // 是否有 top
        bool is_has_top_page() const noexcept;
    private:
        bool is_registered(const PageManage* page) const noexcept;

        lv_obj_t*                             root_     = nullptr; // 唯一拥有: 析构时 lv_obj_delete
        PageManage*                           top_page_ = nullptr; // 当前 top (非拥有)
        std::array<PageManage*, kMaxPageNum>  pages_{};            // 一级页登记表 (非拥有)
    };
} // namespace ui
