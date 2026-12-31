# 独立设备模拟器（控制台程序，无界面）
qt_add_executable(iot-simulator
    simulator_main.cpp
    simulatordevice.h
    simulatordevice.cpp
)

target_include_directories(iot-simulator PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(iot-simulator
    PRIVATE
        iotcore
        Qt6::Network
)
