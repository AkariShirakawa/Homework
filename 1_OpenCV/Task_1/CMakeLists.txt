# 版本声明 名字 语言
cMake_minimum_required(VERSION 3.28.3)
project(opencv_1 CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# CMAKE_EXPORT_COMPILE_COMMANDS 设为 ON，生成 compile_commands.json 文件



# 查找opencv库
find_package(OpenCV REQUIRED)
# 库名字 附加选项（表示必须找到）自动生成两个存放头文件和库文件的变量



# 创建Task_1可执行程序
add_executable(part1_coin_extraction src/part1_coin_extraction.cpp)
# 程序名 源文件 编译程序

# 为Task_1添加opencv头文件目录
target_include_directories(part1_coin_extraction PRIVATE ${OpenCV_INCLUDE_DIRS})

# 为Task_1链接Opencv的库
target_link_libraries(part1_coin_extraction PRIVATE ${OpenCV_LIBS})



# 创建Task_2
add_executable(part2_contour_area src/part2_contour_area.cpp)

target_include_directories(part2_contour_area PRIVATE ${OpenCV_INCLUDE_DIRS})

target_link_libraries(part2_contour_area PRIVATE ${OpenCV_LIBS})
