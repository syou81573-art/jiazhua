cmake_minimum_required(VERSION 3.13)
set(BOARD gripper6264)
set(BOARD_SEARCH_PATH ${CMAKE_CURRENT_LIST_DIR}/boards)
set(HPM_BUILD_TYPE ram)
set(CUSTOM_GCC_LINKER_FILE ${CMAKE_CURRENT_LIST_DIR}/boards/gripper6264/ram_dlm.ld)
set(HPM_SDK_LD_NO_NANO_SPECS 1)
set(CONFIG_FREERTOS 1)
set(CONFIG_FREERTOS_HEAP custom)
find_package(hpm-sdk REQUIRED HINTS $ENV{HPM_SDK_BASE})
project(hpm_gripper_0x2b C ASM)
sdk_compile_options(-Os -g3 -Wall -Wextra)
sdk_compile_definitions(-DCONFIG_NDEBUG_CONSOLE=1
 -DUSE_NONVECTOR_MODE=1 -DDISABLE_IRQ_PREEMPTIVE=1
 -DCONFIG_DISABLE_GLOBAL_IRQ_ON_STARTUP=1
 -DCONFIG_NOT_ENABLE_ICACHE=1 -DCONFIG_NOT_ENABLE_DCACHE=1
 -DHPM_SPI_DRV_DEFAULT_RETRY_COUNT=20000 -DGW_LOG_ENABLED=1)
sdk_inc(include bsp)
sdk_app_inc(drivers vendor/icm45686)
sdk_app_src(app/main.c app/app_config.c app/app_runtime.c app/app_startup.c app/app_health.c
 services/sensor_store.c services/sensor_mailbox.c services/sensor_report.c
 modules/motor/motor.c protocol/gw_protocol.c drivers/motor/hemm_codec.c drivers/motor/hemm_identity.c
 bsp/gw_port_hpm.c bsp/gw_os_freertos.c bsp/gw_spi_dma.c bsp/gw_uart_dma.c
 drivers/icm45686.c drivers/paxini3025.c drivers/ft_stream.c config/nv_store.c
 modules/tactile/tactile.c modules/imu/imu.c modules/force/force.c
 vendor/icm45686/inv_imu_driver.c vendor/icm45686/inv_imu_transport.c)
 sdk_compile_definitions(-DBUFFER_SIZE_UP=4096
  -DSEGGER_RTT_MAX_NUM_UP_BUFFERS=1 -DSEGGER_RTT_MAX_NUM_DOWN_BUFFERS=1)
 set(RTT_ROOT $ENV{HPM_SDK_BASE}/middleware/segger_rtt)
 sdk_app_inc(${RTT_ROOT}/RTT ${RTT_ROOT}/Config)
 sdk_app_src(bsp/gw_heartbeat_log.c ${RTT_ROOT}/RTT/SEGGER_RTT.c)
 set_source_files_properties(${RTT_ROOT}/RTT/SEGGER_RTT.c PROPERTIES
  COMPILE_OPTIONS "-include;${CMAKE_CURRENT_LIST_DIR}/bsp/gw_rtt_memory_order.h")
