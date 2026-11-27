#ifndef PAGE_ROUTER_HPP
#define PAGE_ROUTER_HPP
#include "page-manage.hh"
#include <cstddef>

namespace ui
{
// 同时存在的页面层数上限 (返回栈深度)
inline constexpr std::size_t kMaxPageStack = 4U;

/**
 * @brief 页面调度器 (只调度, 不拥有)
 * @note 栈里存 PageManage* (非拥有); 页面生死归调用方
 * @note pop() 只隐藏, 不删除页面
 * @note 线程: 与 PageManage 一样, 只在 UI 任务里调用 (或调用方持 UI 锁)
 */
class PageRouter
{
public:
    /**
     * @brief 构造函数
     * @param parent 挂载点 (非拥有); nullptr = MainWindow::get()->root()
     */
    explicit PageRouter(lv_obj_t* parent = nullptr);
    ~PageRouter();

    PageRouter(const PageRouter&) = delete;
    PageRouter& operator=(const PageRouter&) = delete;

    /**
     * @brief 入栈: 隐藏当前页, 新页置顶显示
     * @return true = 成功; false = 栈满 / 页面无效 / 已在栈里
     * @note 不限制页面原挂在哪一层: 父节点不同会自动 reparent 到本 router 的挂载点
     */
    bool push(PageManage& page);

    /**
     * @brief 出栈: 只隐藏, 页面仍有效, 可再次 push
     * @return true = 成功; false = 栈空
     */
    bool pop();

    /**
     * @brief 出栈并销毁: 删掉页面树, 页面变为无效空壳
     * @return true = 成功; false = 栈空
     * @note 删完就是删完: 该 PageManage 的 id / 页面句柄全部清空,
     *       不能再 push, 也不参与后续任何操作; 要再用就重新构造
     * @note 销毁的是页面内容; C++ 对象本身不归 Router 所有所以还有page空壳但是析构函数会调用清理
     */
    bool pop_destroy();

    /**
     * @brief 替换栈顶页 (旧页只隐藏)
     * @return true = 成功; false = 栈空 / 页面无效
     */
    bool replace(PageManage& page);

    // 清空栈: 全部隐藏, 不删除页面
    void clear();

    // 栈顶页 (空栈返回 nullptr)
    PageManage* top() const { return at(0U); }

    /**
     * @brief 按层取页 (只读, 只拿来看)
     * @param level 0 = 栈顶, 1 = 栈顶下一层, 2 = ...
     * @return 页面指针; level 越过栈顶(含空栈)返回 nullptr
     * @note 只读接口: 不改栈、不出栈, 也没有"越过栈顶"的直接操作
     *       真正的入栈/出栈只能走 push/pop/replace/clear
     */
    PageManage* at(std::size_t level) const;
    PageManage* operator[](std::size_t level) const { return at(level); }

    bool is_empty() const { return depth_ == 0U; }
    std::size_t depth() const { return depth_; }
    lv_obj_t* get_parent() const { return parent_; }

private:
    // 这个页是否已经在栈里 (按身份 id 比较)
    bool contains(const PageManage* page) const;

    PageManage* pages_[kMaxPageStack]{}; // 返回栈 (非拥有)
    lv_obj_t*   parent_ = nullptr;       // 挂载点 (非拥有)
    std::size_t depth_  = 0U;            // 当前深度
};
} // namespace ui

#endif // PAGE_ROUTER_HPP
