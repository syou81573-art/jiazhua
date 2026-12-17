cmake_minimum_required(VERSION 3.16)
project(gripper_boot_core C)
# Deliberately only a portable library: the HPM BSP/handoff is still a design skeleton.
# This target cannot produce a firmware image for flashing.
add_library(gripper_boot_core STATIC src/bl_core.c)
target_include_directories(gripper_boot_core PUBLIC include)
set_target_properties(gripper_boot_core PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES)
include(CTest)
if(BUILD_TESTING)
  add_executable(boot_core_tests tests/test_core.c)
  target_link_libraries(boot_core_tests PRIVATE gripper_boot_core)
  add_test(NAME boot_core_tests COMMAND boot_core_tests)
endif()
