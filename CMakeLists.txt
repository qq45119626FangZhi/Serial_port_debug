cmake_minimum_required(VERSION 3.19)
project(SerialPort LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets SerialPort Network)

qt_standard_project_setup()

qt_add_executable(SerialPort
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    serial_port/serial_port_page.cpp
    serial_port/serial_port_page.h
    serial_port/serial_port_page.ui
    mqtt/mqtt_page.cpp
    mqtt/mqtt_page.h
    mqtt/mqtt_page.ui
    mqtt/mqtt_client.cpp
    mqtt/mqtt_client.h
)

target_link_libraries(SerialPort
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::SerialPort
        Qt::Network
)

install(TARGETS SerialPort
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET SerialPort
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})