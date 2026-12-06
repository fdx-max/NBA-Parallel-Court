# 界面全部用代码搭建；主题图标由下方的 qt_add_resources 处理。
# 关闭 AUTOUIC/AUTORCC，
# 否则形如 ui_common.h 的头文件会被误认为 uic 生成的界面头文件。
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC OFF)
set(CMAKE_AUTORCC OFF)

find_package(Qt6 REQUIRED COMPONENTS Widgets Concurrent)

# 桌面前端只依赖 nba_core 提供的接口，不改动引擎源码。
add_executable(nba_desktop
    main.cpp
    app_context.cpp
    app_context.h
    ui_common.cpp
    ui_common.h
    match_page.cpp
    match_page.h
    season_page.cpp
    season_page.h
    league_page.cpp
    league_page.h
    personal_page.cpp
    personal_page.h
    editor_page.cpp
    editor_page.h
    main_window.cpp
    main_window.h
)
target_link_libraries(nba_desktop PRIVATE nba_core Qt6::Widgets Qt6::Concurrent)
qt_add_resources(nba_desktop "desktop_theme"
    PREFIX "/theme"
    FILES
        assets/caret-light.png
        assets/caret-dark.png
        assets/check-light.png
        assets/check-dark.png
)
target_compile_features(nba_desktop PRIVATE cxx_std_20)
if(MSVC)
    target_compile_options(nba_desktop PRIVATE /utf-8)
endif()
# 作为 Windows 图形程序启动，不弹出控制台窗口。
set_target_properties(nba_desktop PROPERTIES WIN32_EXECUTABLE TRUE)

# 复用顶层定义的函数，把四张 CSV 复制到桌面程序旁边。
nba_copy_game_data(nba_desktop)
