#pragma once
#include "lvgl/lvgl.h"
#include <array>
#include <cstddef>
#include <optional>

namespace ui
{
    /*
     * 页面树 (root 是全局节点, PageManage 只借用, 不拥有)
     *
     *  root                          ← 全局根: 由 MainWindow 持有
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

    // 同时存活的1级页面数上限 (槽位可复用,可以理解为应用最大页面数, 不是页面总数, 二级及更深页面数无上限)
    inline constexpr std::size_t kMaxPageNum = 2U;

    // 参与全局查找的存活页面数上限 (含二级/三级; 超出部分 find 不到)
    inline constexpr std::size_t kMaxLivePages = 8U;

    /**
     * @brief 页面类型标记: 每种类型地址唯一, 不用维护全局枚举
     * @code page.set_tag<SettingPage>();
     *       auto* p = MainWindow::get()->find(PageManage::tag<SettingPage>());
     */
    template <class T>
    struct PageTag
    {
        inline static constexpr char kTag[2] = {0, 0};
    };

    class PageManage
    {
    public:
        /**
         * @brief 构造并创建页面 (铺满父节点)
         * @param parent  挂载父节点 只拿指针, 不拥有
         *                nullptr = 挂到全局根 (一级页面), 并登记进 MainWindow 的空槽
         *                传 parent = 挂在传入节点下 (二级/三级子页面), 不登记
         * @param visible 是否显示; 默认 true, false = 建出来就是隐藏的
         * @note 一级页面要求 MainWindow 已存在且有空槽; 满足不了就不建界面,
         *       page_ 保持 nullptr (管理不到的页面不创建)
         */
        explicit PageManage(lv_obj_t* parent = nullptr, bool visible = true);

        /**
         * @brief 构造并创建指定大小的页面
         * @param parent  同上一个构造
         * @param width   宽度; LV_PCT(x) = 父节点百分比, 也可传像素
         * @param height  高度; 同上
         * @param visible 是否显示
         */
        PageManage(lv_obj_t* parent, int32_t width, int32_t height, bool visible = true);

        /**
         * @brief 构造并创建指定位置和大小的页面
         * @param parent  同上一个构造
         * @param x       左上角 x
         * @param y       左上角 y
         * @param width   宽度; LV_PCT(x) = 父节点百分比, 也可传像素
         * @param height  高度; 同上
         * @param visible 是否显示
         */
        PageManage(lv_obj_t* parent, int32_t x, int32_t y, int32_t width, int32_t height, bool visible = true);

        /**
         * @brief 设置页面位置
         * @param x 左上角 x
         * @param y 左上角 y
         */
        void set_position(int32_t x, int32_t y) noexcept;

        /**
         * @brief 设置页面尺寸比例
         * @param width  宽度; LV_PCT(x) = 父节点百分比, 也可传像素
         * @param height 高度; 同上
         */
        void set_proportion(int32_t width, int32_t height) noexcept;

        /**
         * @brief 析构: 删除本页面 (连同整棵子树)
         * @note 页面已随 root 一起删除时, 析构前会被 detach(), 不会重复删除
         */
        ~PageManage();

        /**
         * @brief 显式销毁页面, 不用等生命周期结束
         * @note 删除页面 (连同整棵子树)、从 MainWindow 登记表摘除、句柄失效
         * @note 可重复调用; 未创建/已销毁时无副作用
         */
        void destroy() noexcept;

        /**
         * @brief 只解绑句柄不删对象 (对象已随父树回收时由 MainWindow 调用)
         */
        void detach() noexcept;

        /**
         * @brief 页面是否创建成功
         * @return true = 页面有效; false = 无 root / 槽位已满 / 创建失败
         */
        bool is_valid() const noexcept { return page_ != nullptr; }

        /**
         * @brief 标记本页类型 (每个类型地址唯一, 不依赖全局枚举)
         * @code page.set_tag<SettingPage>();
         */
        template <class T>
        void set_tag() noexcept { tag_ = PageManage::tag<T>(); }

        /**
         * @brief 取某个类型的标记 (不要求该类型页面存在)
         */
        template <class T>
        static const void* tag() noexcept { return &PageTag<T>::kTag; }

        // 本页标记 (未标记 = nullptr)
        const void* get_tag() const noexcept { return tag_; }

        /**
         * @brief 全局按标记查找存活页面 (含二级/三级)
         * @return 页面指针; 没有/已被销毁返回 nullptr
         */
        static PageManage* find(const void* tag) noexcept;

        /**
         * @brief 改挂到新的父节点 (router 跨层跳转时自动调用)
         * @note 只搬 lv_obj, 不改变所有权; 页面已销毁/父节点相同则无操作
         */
        void reparent(lv_obj_t* parent) noexcept;

        /**
         * @brief 本页身份 id
         * @return 有值 = 有效页; 空 = 未创建 / 已销毁
         */
        std::optional<std::size_t> get_id() const noexcept { return id_; }

        /**
         * @brief 页面层级
         * @return 1 = 一级页 (挂 root), 2 = 二级页, 3 = 三级页 ...
         *         空 = 无效页 / 不在本窗口树里
         * @note 沿 LVGL 父链走到 root 计深度, 每次 O(深度)
         */
        std::optional<std::size_t> level() const noexcept;

        /**
         * @brief 当前存活的页面对象数 (含一级/二级/三级)
         * @note 全局计数, 用于检查有没有漏删; 全部回收后应为 0
         */
        static std::size_t live_count() noexcept;

        PageManage(const PageManage&) = delete;
        PageManage& operator=(const PageManage&) = delete;

        lv_obj_t* get_parent() const noexcept { return parent_; }
        lv_obj_t* get_page() const noexcept { return page_; }

        void hide() noexcept;
        void show() noexcept;
    private:
        std::optional<std::size_t> id_;               // 全局计数分配的身份 (空 = 无效)
        const void*                tag_    = nullptr; // 类型标记 (set_tag 设置)
        lv_obj_t*                  parent_ = nullptr; // 父节点 (非拥有)
        lv_obj_t*                  page_   = nullptr; // 本页面 (拥有)
    };

    /**
     * @brief UI 主窗口
     * @note 拥有全局根; 生命周期同屏幕, 通常在 UI 入口创建一次
     * @note 三种创建方式:
     *   1. 局部对象: MainWindow win;          自动存储, 离开作用域即回收 (推荐)
     *   2. 动态非堆: MainWindow::create();    内部静态存储, 不占系统堆, 与 destroy 配对
     *   3. 动态堆  : new MainWindow();        PC / 测试用 (pc 端本人八成直接用 Qt, 这里只是测试)
     * @note 析构会删除整棵 UI 树, 需在 LVGL deinit 之前
     */
    class MainWindow
    {
    public:
        /**
         * @brief 构造函数
         * @param parent 父节点; nullptr = 当前活动屏幕 (lv_screen_active)
         * @note 构造即登记为全局根: 栈上 / create() / new 任一种方式都生效,
         *       PageManage(nullptr) 通过 MainWindow::get() 找到它
         * @note 同一时刻只应存在一个窗口, 后创建者会覆盖登记
         */
        explicit MainWindow(lv_obj_t* parent = nullptr);
        ~MainWindow();

        MainWindow(const MainWindow&) = delete;
        MainWindow& operator=(const MainWindow&) = delete;

        /**
         * @brief 动态非堆创建
         * @param parent 父节点; nullptr = 当前活动屏幕
         * @return 全局根; 已有窗口(栈/堆/create)就直接返回那一个
         * @note 静态存储 + placement new, 不走系统堆
         * @note 与 destroy() 配对; MCU 上静态存储不会自动析构
         */
        static MainWindow* create(lv_obj_t* parent = nullptr) noexcept;

        /**
         * @brief 取当前活着的全局根
         * @return 窗口指针 (栈上 / create() / new 都算); 没有返回 nullptr
         */
        static MainWindow* get() noexcept;

        /**
         * @brief 销毁 create() 建在静态存储里的实例
         * @note 栈/堆实例不受影响, 归调用方自己析构; 未创建时无副作用
         */
        static void destroy() noexcept;

        /**
         * @brief 全局根节点 (非拥有者视角: 由本对象拥有)
         * @return root 句柄; 构造失败时可能为 nullptr
         */
        lv_obj_t* root() const noexcept { return root_; }

        /**
         * @brief 登记一级页面到第一个空槽
         * @return true = 登记成功; false = 槽位已满 或 该页已登记/已绑定对象
         */
        bool attach_page(PageManage& page) noexcept;

        /**
         * @brief 从登记表摘除指定页面 (若是 top_page 一并清掉)
         */
        void detach_page(const PageManage* page) noexcept;

        /**
         * @brief 设置当前最顶层活动页面 (随时可调, 动态切换)
         * @param page 目标页面
         * @return true = 设置成功; false = 该页未登记 或 页面无效
         * @note 旧 top 只降级不隐藏; 要隐藏请自己调 hide()
         * @note 新 top 会取消隐藏并移到最顶层
         */
        bool set_top_page(PageManage& page) noexcept;

        /**
         * @brief 移除 top 设置: 当前 top 页降级到最底层
         * @param hide 降级后是否隐藏; 默认 false = 仍然显示
         * @note 没有 top 时无副作用
         */
        void remove_top_page(bool hide = false) noexcept;

         /**
         * @brief 获取当前最顶层活动页面
         * @return 当前最顶层活动页面
         */
        PageManage* get_top_page() const noexcept;

        /**
         * @brief 获取指定索引的页面
         * @param index 页面索引
         * @return 页面指针; 越界或槽位为空返回 nullptr
         * @note 只登记不拥有, 页面对象由 PageManage 自己管
         */
        PageManage* get_page(std::size_t index) const noexcept;

        /**
         * @brief 全局按标记找页面 (含二级/三级)
         * @param tag PageManage::tag<T>() 或 page.get_tag()
         * @return 页面指针; 找不到返回 nullptr
         */
        PageManage* find(const void* tag) const noexcept;

        /**
         * @brief 是否有 top_page
         * @return true = 有 top_page; false = 没有 top_page
         */
        bool is_has_top_page() const noexcept;
    private:
        bool is_registered(const PageManage* page) const noexcept;

        lv_obj_t*                             root_     = nullptr; // 唯一拥有: 析构时 lv_obj_delete
        PageManage*                           top_page_ = nullptr; // 当前最顶层活动页面 (非拥有)
        std::array<PageManage*, kMaxPageNum>  pages_{};            // 一级页面登记表 (非拥有)
    };
} // namespace ui
