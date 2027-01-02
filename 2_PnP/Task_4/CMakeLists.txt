#基础声明
cmake_minimum_required(VERSION 3.28.3)
project(Task_4 CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenCV REQUIRED)#!

add_executable(pnp_solver src/pnp_solver.cpp)
target_include_directories(pnp_solver PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include ${OpenCV_INCLUDE_DIRS})#!
#保证编译时能找到头文件
target_link_libraries(pnp_solver PRIVATE ${OpenCV_LIBS})
#链接库文件
