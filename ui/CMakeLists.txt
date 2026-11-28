set(ui_dir ${CMAKE_CURRENT_LIST_DIR})
set(ui_srcs
    ${ui_dir}/page/page-layout/page-layout.cc
    ${ui_dir}/bridge/lvgl-port.cc
    ${ui_dir}/page/page-manage/page-manage.cc
    ${ui_dir}/page/page-router/page-router.cc
    ${ui_dir}/theme/ui-theme.cc
)
set(ui_includes
    ${ui_dir}/page/page-layout/
    ${ui_dir}/bridge/
    ${ui_dir}/page/page-manage/
    ${ui_dir}/page/page-router/
    ${ui_dir}/theme/
)

idf_component_register(
    SRCS "${ui_srcs}"
    INCLUDE_DIRS "${ui_includes}"
    REQUIRES
        lvgl
        esp-branch-mini-tree
)
