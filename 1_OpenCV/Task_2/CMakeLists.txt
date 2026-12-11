# 基础声明
cMake_minimum_required(VERSION 3.28.3)
project(opencv_1 CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 查找OpenCV外部库
find_package(OpenCV REQUIRED)

# 创建Task_2的可执行程序
add_executable(part1_sign_detection src/part1_sign_detection.cpp)

# 添加OpenCV头文件目录
target_include_directories(part1_sign_detection PRIVATE ${OpenCV_INCLUDE_DIRS})

# 链接OpenCV库
target_link_libraries(part1_sign_detection PRIVATE ${OpenCV_LIBS})
