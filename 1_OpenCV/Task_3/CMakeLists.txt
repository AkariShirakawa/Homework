#基础声明
cMake_minimum_required(VERSION 3.28.3)
project(opencv_1 CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenCV REQUIRED)

#armor_detector.cpp
add_executable(armor_detector src/armor_detector.cpp)
target_include_directories(armor_detector PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(armor_detector PRIVATE ${OpenCV_LIBS})

#armor_detector_impl.cpp
add_library(armor_detector_impl SHARED src/armor_detector_impl.cpp)
target_include_directories(armor_detector_impl PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(armor_detector_impl PRIVATE ${OpenCV_LIBS})
#lib .so是自动生成的，不要手动写
#可执行文件编译需要对应cpp有main

#hpp头文件 给编译目标指定头文件搜索路径
target_include_directories(armor_detector PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${OpenCV_INCLUDE_DIRS})
#${CMAKE_CURRENT_SOURCE_DIR}：CMakeLists.txt所在目录
target_include_directories(armor_detector_impl PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${OpenCV_INCLUDE_DIRS})
