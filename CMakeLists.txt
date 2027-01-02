cmake_minimum_required(VERSION 3.19)
project(IotTcpMonitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network Svg)

qt_standard_project_setup()

# qt_standard_project_setup() 只打开 AUTOMOC / AUTOUIC，不打开 AUTORCC；
# 不显式打开的话 .qrc 会被静默忽略（能编译通过，但程序里取不到资源）。
set(CMAKE_AUTORCC ON)

# 子项目：src（共享核心 + 界面主程序）与 simulator（独立模拟器）
add_subdirectory(src)
add_subdirectory(simulator)
