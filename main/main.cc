#include "app_thread.hh"
#include "system_init.h"
#include "driver.h"
void mini_tree_pre_init()
{
    mini_tree_pre_os_init();
    board_register_all_drivers();
    mini_tree_start_tasks();
}

extern "C" void app_main(void)
{
    mini_tree_pre_os_init();
    app::register_thread();
    system_init_complete();
}
