cmake_minimum_required(VERSION 3.13)
set(BOARD gripper6264)
set(BOARD_SEARCH_PATH ${CMAKE_CURRENT_LIST_DIR}/boards)
set(HPM_BUILD_TYPE ram)
set(HPM_SDK_LD_NO_NANO_SPECS 1)
find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(two_finger_gripper)
set(GRIPPER_APP sensors CACHE STRING "Custom PCB application: sensors, imu, force485 or gateway")
set_property(CACHE GRIPPER_APP PROPERTY STRINGS sensors imu force485 gateway)
sdk_compile_options(-Os -g3)
sdk_compile_definitions(-DCONFIG_NDEBUG_CONSOLE=1
    -DCONFIG_DISABLE_GLOBAL_IRQ_ON_STARTUP=1
    -DCONFIG_NOT_ENABLE_ICACHE=1 -DCONFIG_NOT_ENABLE_DCACHE=1
    -DHPM_SPI_DRV_DEFAULT_RETRY_COUNT=200000
    -DBUFFER_SIZE_UP=4096
    -DSEGGER_RTT_MAX_NUM_UP_BUFFERS=1 -DSEGGER_RTT_MAX_NUM_DOWN_BUFFERS=1)
sdk_app_inc(include)
if(GRIPPER_APP STREQUAL "sensors")
    sdk_compile_definitions(-DGRIPPER_RS485_TEST=1)
    sdk_app_src(src/sensors/main.c src/sensors/dual_tactile.c
        src/sensors/can0_test.c src/sensors/canfd_force.c
        src/sensors/rs485_test.c src/sensors/rtt_output.c src/drivers/paxini.c)
elseif(GRIPPER_APP STREQUAL "imu")
    sdk_app_inc(vendor/icm45686)
    sdk_app_src(src/imu_monitor/main.c src/imu_monitor/rtt_output.c
        src/drivers/imu.c src/common/imu_format.c
        vendor/icm45686/inv_imu_driver.c vendor/icm45686/inv_imu_transport.c)
elseif(GRIPPER_APP STREQUAL "force485" OR GRIPPER_APP STREQUAL "gateway")
    set(FORCE485_BAUD 115200 CACHE STRING "RS-485 sensor baud rate")
    set(FORCE485_STATION 1 CACHE STRING "RS-485 Modbus station")
    set(FORCE485_PARITY 0 CACHE STRING "RS-485 parity: 0 none, 1 odd, 2 even")
    set(FORCE485_STOP_BITS 1 CACHE STRING "RS-485 stop bits: 1 or 2")
    sdk_compile_definitions(-DFORCE485_BAUD=${FORCE485_BAUD} -DFORCE485_STATION=${FORCE485_STATION}
        -DFORCE485_PARITY=${FORCE485_PARITY} -DFORCE485_STOP_BITS=${FORCE485_STOP_BITS})
    sdk_app_src(src/force485/main.c src/common/force485_protocol.c)
    if(GRIPPER_APP STREQUAL "gateway")
        sdk_compile_definitions(-DFORCE485_EMBEDDED=1)
        sdk_app_src(src/can_gateway/main.c src/common/can_gateway_queue.c)
    endif()
else()
    message(FATAL_ERROR "GRIPPER_APP must be sensors, imu, force485 or gateway")
endif()
set(RTT_ROOT $ENV{HPM_SDK_BASE}/middleware/segger_rtt)
sdk_app_inc(${RTT_ROOT}/RTT ${RTT_ROOT}/Config)
sdk_app_src(${RTT_ROOT}/RTT/SEGGER_RTT.c)
set_source_files_properties(${RTT_ROOT}/RTT/SEGGER_RTT.c PROPERTIES
    COMPILE_OPTIONS "-include;${CMAKE_CURRENT_LIST_DIR}/include/rtt_memory_order.h")
