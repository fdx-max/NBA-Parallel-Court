cmake_minimum_required(VERSION 3.21)
project(NBAParallelCourt LANGUAGES CXX)

add_library(nba_core STATIC
    ability.cpp
    career.cpp
    game_api.cpp
    personal_career.cpp
    player_editor.cpp
    score.cpp
    season.cpp
    tactics.cpp
    team.cpp
)
target_include_directories(nba_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(nba_core PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(nba_core PUBLIC /utf-8)
endif()

add_executable(nba_games main.cpp)
target_link_libraries(nba_games PRIVATE nba_core)

# 将球队数据复制到可执行文件旁边，供桌面入口和控制台入口读取。
function(nba_copy_game_data target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PROJECT_SOURCE_DIR}/players.csv"
            "${PROJECT_SOURCE_DIR}/teams.csv"
            "${PROJECT_SOURCE_DIR}/rosters.csv"
            "${PROJECT_SOURCE_DIR}/player_shooting.csv"
            "$<TARGET_FILE_DIR:${target}>"
        VERBATIM
    )
endfunction()

nba_copy_game_data(nba_games)

option(NBA_BUILD_DESKTOP "Build the Qt Widgets desktop application" OFF)
if(NBA_BUILD_DESKTOP)
    add_subdirectory(desktop)
endif()
