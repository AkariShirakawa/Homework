#0声明
cmake_minimum_required(VERSION 3.28.3)
project(point_stats CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#1.1创建三个静态库 Target
    add_library(core_lib STATIC
    modules/core/src/point.cpp
    modules/core/src/vec_math.cpp
    )

    add_library(io_lib STATIC
    modules/io/src/loader.cpp
    modules/io/src/printer.cpp
    )

    add_library(stats_lib STATIC
    modules/stats/src/summary.cpp
    modules/stats/src/bounding_box.cpp
    )

    target_include_directories(core_lib PUBLIC modules/core/include)

    target_include_directories(io_lib PUBLIC modules/io/include)

    target_include_directories(stats_lib PUBLIC modules/stats/include)

#1.2使用 `target_link_libraries(... PRIVATE ...)` 描述库之间的依赖关系
    target_link_libraries(io_lib PRIVATE core_lib)

    target_link_libraries(stats_lib PRIVATE core_lib)

#1.3将 `analyzer` 修改为仅包含 `apps/analyzer/main.cpp`，并链接其所需的静态库
    add_executable(analyzer apps/analyzer/main.cpp)
    target_link_libraries(analyzer PRIVATE io_lib stats_lib)

#1.4新增第二个可执行程序 Target `validator`
    add_executable(validator apps/validator/main.cpp)
    target_link_libraries(validator PRIVATE io_lib)
