#1.1声明最低 CMake 版本为你当前的 CMake 版本
cmake_minimum_required(VERSION 3.28.3)

#1.2声明项目名称和语言
project(point_stats CXX)

#1.3开启编译命令导出
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#1.4将apps/analyzer/main.cpp和module的6个cpp文件直接构建为analyzer可执行程序
add_executable(analyzer
    apps/analyzer/main.cpp
    modules/core/src/point.cpp
    modules/core/src/vec_math.cpp
    modules/io/src/loader.cpp
    modules/io/src/printer.cpp
    modules/stats/src/summary.cpp
    modules/stats/src/bounding_box.cpp)
