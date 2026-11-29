cmake_minimum_required(VERSION 3.20)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(TOOLCHAIN_PREFIX arm-none-eabi-)
set(CMAKE_C_COMPILER ${TOOLCHAIN_PREFIX}gcc)
set(CMAKE_ASM_COMPILER ${TOOLCHAIN_PREFIX}gcc)
set(CMAKE_C_COMPILER_ID GNU)
set(CMAKE_C_COMPILER_FORCED TRUE)

project(stm32-f103zet6 C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(TARGET ${PROJECT_NAME}.elf)
set(MCU_FLAGS
  -mcpu=cortex-m3
  -mthumb
  -mfloat-abi=soft
)
set(DEFINES
  STM32F103xE
  USE_HAL_DRIVER
  HSE_VALUE=8000000U
)
set(USBD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/ST/STM32_USB_Device_Library)

set(INCLUDES
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc/board
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc/app
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc/usb
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Include
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F1xx/Include
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Inc
  ${USBD_DIR}/Core/Inc
  ${USBD_DIR}/Class/CDC/Inc
  ${USBD_DIR}/Class/CompositeBuilder/Inc
)

file(GLOB_RECURSE HAL_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Src/*.c
)
list(FILTER HAL_SOURCES EXCLUDE REGEX ".*_template\\.c$")

file(GLOB_RECURSE BOARD_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/drivers/*.c
)

# 应用层：按键界面、小游戏等，和板级驱动分开放
file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/app/*.c
)

# ---------------------------------------------------------------------------
# USB 设备栈：Middlewares 里是 ST 官方 Device Library（Core + CDC 类），
# Core/Src/usb 下是 usbd_conf / usbd_desc 这层胶水。
# ---------------------------------------------------------------------------
file(GLOB_RECURSE USBD_SOURCES CONFIGURE_DEPENDS
  ${USBD_DIR}/Core/Src/*.c
  ${USBD_DIR}/Class/CDC/Src/*.c
)

file(GLOB_RECURSE USB_GLUE_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/usb/*.c
)

# ---------------------------------------------------------------------------
# LVGL 9.6 中间件（源码在 Middlewares/lvgl，按静态库编译）
# v9 的公共头文件挪到了 include/lvgl 下，配置通过 LV_CONF_INCLUDE_SIMPLE 定位。
# ---------------------------------------------------------------------------
set(LVGL_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/lvgl)
file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS ${LVGL_DIR}/src/*.c)

add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC
  ${LVGL_DIR}
  ${LVGL_DIR}/include
  ${LVGL_DIR}/include/lvgl
  ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32F1xx_HAL_Driver/Inc
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F1xx/Include
  ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Include
)
target_compile_definitions(lvgl PUBLIC
  LV_CONF_INCLUDE_SIMPLE
  LV_LVGL_H_INCLUDE_SIMPLE
  STM32F103xE
  USE_HAL_DRIVER
  HSE_VALUE=8000000U
)
target_compile_options(lvgl PRIVATE
  ${MCU_FLAGS}
  -O2
  -g
  -ffunction-sections
  -fdata-sections
  -w
)

set(SOURCES
  Core/Src/main.c
  Core/Src/stm32f1xx_it.c
  Core/Src/system_stm32f1xx.c
  Core/Src/startup_stm32f103xe.s
  ${HAL_SOURCES}
  ${BOARD_SOURCES}
  ${APP_SOURCES}
  ${USBD_SOURCES}
  ${USB_GLUE_SOURCES}
)

add_executable(${TARGET} ${SOURCES})
target_link_libraries(${TARGET} PRIVATE lvgl)

target_include_directories(${TARGET} PRIVATE ${INCLUDES})
target_compile_definitions(${TARGET} PRIVATE ${DEFINES})
target_compile_options(${TARGET} PRIVATE
  ${MCU_FLAGS}
  -O2
  -g
  -ffunction-sections
  -fdata-sections
  -Wall
  -Wextra
  -Wno-unused-parameter
  -Wno-missing-field-initializers
)
target_link_options(${TARGET} PRIVATE
  ${MCU_FLAGS}
  -Wl,--gc-sections
  -Wl,-Map=${CMAKE_BINARY_DIR}/${PROJECT_NAME}.map,--cref
  -T${CMAKE_CURRENT_SOURCE_DIR}/Core/STM32F103XE_FLASH.ld
  --specs=nano.specs
  --specs=nosys.specs
)

add_custom_command(TARGET ${TARGET} POST_BUILD
  COMMAND ${TOOLCHAIN_PREFIX}objcopy -O binary $<TARGET_FILE:${TARGET}> ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.bin
  COMMAND ${TOOLCHAIN_PREFIX}objcopy -O ihex $<TARGET_FILE:${TARGET}> ${CMAKE_BINARY_DIR}/${PROJECT_NAME}.hex
  COMMAND ${TOOLCHAIN_PREFIX}size -A $<TARGET_FILE:${TARGET}>
  COMMENT "Generating binary, hex and size report"
)
