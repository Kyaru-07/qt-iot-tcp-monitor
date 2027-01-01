# 共享核心：协议编解码 + 按行切帧（两个可执行程序共用）
add_library(iotcore STATIC
    core/protocol.h
    core/protocol.cpp
    net/lineframer.h
    net/lineframer.cpp
)

target_include_directories(iotcore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(iotcore
    PUBLIC
        Qt6::Core
)

# 带界面的监控平台主程序
qt_add_executable(IotTcpMonitor
    WIN32 MACOSX_BUNDLE
    main.cpp
    net/tcpserver.h
    net/tcpserver.cpp
    ui/mainwindow.h
    ui/mainwindow.cpp
    ui/mainwindow.ui
    device/devicemanager.h
    device/devicemanager.cpp
)

target_link_libraries(IotTcpMonitor
    PRIVATE
        iotcore
        Qt6::Widgets
        Qt6::Network
)

install(TARGETS IotTcpMonitor
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET IotTcpMonitor
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
