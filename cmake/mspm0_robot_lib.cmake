# MSPM0_Robot_Lib 一键接入宏：零 SysConfig，直接由 board.json 生成硬件初始化并装配固件。

set(MSPM0_ROBOT_LIB_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")

function(mspm0_add_robot_firmware)
    cmake_parse_arguments(ARG
        ""
        "TARGET;BOARD_JSON;CONFIG_DIR"
        "APP_SOURCES;APP_INCLUDE_DIRS"
        ${ARGN})

    if(NOT ARG_TARGET)
        message(FATAL_ERROR "mspm0_add_robot_firmware requires TARGET")
    endif()
    if(NOT ARG_BOARD_JSON OR NOT EXISTS "${ARG_BOARD_JSON}")
        message(FATAL_ERROR "mspm0_add_robot_firmware requires an existing BOARD_JSON")
    endif()

    set(CMAKE_C_STANDARD 11 PARENT_SCOPE)
    set(CMAKE_C_STANDARD_REQUIRED ON PARENT_SCOPE)
    set(CMAKE_C_EXTENSIONS ON PARENT_SCOPE)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON PARENT_SCOPE)

    # 自动探测本机 MSPM0 SDK 与 OpenOCD（缺失烧录器不阻断固件编译）。
    set(_sdk_candidates
        "$ENV{MSPM0_SDK_DIR}"
        "D:/Project/XRproject/MSPM0G3507_LibXR_Template/mspm0-sdk"
        "D:/tools/ti/mspm0_sdk_2_10_00_04"
        "D:/CCSToolchain/mspm0_sdk_2_09_00_01"
        "C:/ti/mspm0_sdk_2_09_00_01")
    set(_sdk_default "")
    foreach(_c IN LISTS _sdk_candidates)
        if(_c AND EXISTS "${_c}/.metadata/product.json")
            set(_sdk_default "${_c}")
            break()
        endif()
    endforeach()
    set(MSPM0_SDK_DIR "${_sdk_default}" CACHE PATH "Path to MSPM0 SDK root")
    if(NOT EXISTS "${MSPM0_SDK_DIR}/.metadata/product.json")
        message(FATAL_ERROR "MSPM0 SDK not found. Set -DMSPM0_SDK_DIR=<path>.")
    endif()

    set(_openocd_candidates
        "$ENV{OPENOCD_EXE}"
        "D:/STM32_Tools/xpack-openocd/xpack-openocd-0.12.0-7/bin/openocd.exe"
        "D:/Toolchain/xpack-openocd-0.12.0-7-win32-x64/xpack-openocd-0.12.0-7/bin/openocd.exe")
    set(_openocd_default "")
    foreach(_c IN LISTS _openocd_candidates)
        if(_c AND EXISTS "${_c}")
            set(_openocd_default "${_c}")
            break()
        endif()
    endforeach()
    if(NOT _openocd_default)
        find_program(_openocd_in_path NAMES openocd openocd.exe)
        if(_openocd_in_path)
            set(_openocd_default "${_openocd_in_path}")
        endif()
    endif()
    set(OPENOCD_EXE "${_openocd_default}" CACHE FILEPATH "Optional OpenOCD path")
    set(_openocd_scripts_default "")
    if(OPENOCD_EXE AND EXISTS "${OPENOCD_EXE}")
        get_filename_component(_ob "${OPENOCD_EXE}" DIRECTORY)
        get_filename_component(_or "${_ob}" DIRECTORY)
        if(EXISTS "${_or}/openocd/scripts")
            set(_openocd_scripts_default "${_or}/openocd/scripts")
        elseif(EXISTS "${_or}/share/openocd/scripts")
            set(_openocd_scripts_default "${_or}/share/openocd/scripts")
        endif()
    endif()
    set(OPENOCD_SCRIPTS_DIR "${_openocd_scripts_default}" CACHE PATH "Optional OpenOCD scripts dir")

    # 从 board.json 读取主控型号（也支持 -DMSPM0_DEVICE=... 显式覆盖）。
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ARG_BOARD_JSON}")
    file(READ "${ARG_BOARD_JSON}" _board_json_text)
    string(JSON _json_mcu ERROR_VARIABLE _json_err GET "${_board_json_text}" "mcu")
    if(_json_err)
        set(_json_mcu "MSPM0G3507")
    endif()
    set(MSPM0_DEVICE "${_json_mcu}" CACHE STRING "Target MSPM0 MCU (MSPM0G3507 or MSPM0G3519)")

    if(MSPM0_DEVICE STREQUAL "MSPM0G3507")
        set(_drv_subdir "mspm0g1x0x_g3x0x")
        set(_startup_name "startup_mspm0g350x_gcc.c")
        set(_lds_name "mspm0g3507.lds")
        set(_mcu_macro "__MSPM0G3507__")
        set(_flash_total 0x00020000)
        set(_flash_max_pages 127)
        set(_ocd_dap "${MSPM0_ROBOT_LIB_ROOT}/openocd/cmsis_dap_mspm0g3507.cfg")
        set(_ocd_xds "${MSPM0_ROBOT_LIB_ROOT}/openocd/xds110_mspm0g3507.cfg")
    elseif(MSPM0_DEVICE STREQUAL "MSPM0G3519")
        set(_drv_subdir "mspm0gx51x")
        set(_startup_name "startup_mspm0g351x_gcc.c")
        set(_lds_name "mspm0g3519.lds")
        set(_mcu_macro "__MSPM0G3519__")
        set(_flash_total 0x00080000)
        set(_flash_max_pages 511)
        set(_ocd_dap "${MSPM0_ROBOT_LIB_ROOT}/openocd/cmsis_dap_mspm0g3519.cfg")
        set(_ocd_xds "${MSPM0_ROBOT_LIB_ROOT}/openocd/xds110_mspm0g3519.cfg")
    else()
        message(FATAL_ERROR "Unsupported MSPM0_DEVICE='${MSPM0_DEVICE}'")
    endif()

    set(_driverlib_dir "${MSPM0_SDK_DIR}/source/ti/driverlib/lib/gcc/m0p/${_drv_subdir}")
    set(_driverlib_a "${_driverlib_dir}/driverlib.a")
    set(_cmsis_dsp_a "${MSPM0_SDK_DIR}/source/third_party/CMSIS/DSP/lib/gcc/m0p/arm_cortexM0l_math.a")
    set(_startup_file "${MSPM0_SDK_DIR}/source/ti/devices/msp/m0p/startup_system_files/gcc/${_startup_name}")
    set(_linker_lds "${MSPM0_SDK_DIR}/source/ti/devices/msp/m0p/linker_files/gcc/${_lds_name}")

    # 调用 tools/board_gen.py 从 board.json 生成硬件初始化代码，彻底替代 SysConfig。
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(_gen_dir "${CMAKE_CURRENT_BINARY_DIR}/board_gen")
    set(_gen_c "${_gen_dir}/ti_msp_dl_config.c")
    set(_gen_h "${_gen_dir}/ti_msp_dl_config.h")
    execute_process(
        COMMAND "${Python3_EXECUTABLE}"
            "${MSPM0_ROBOT_LIB_ROOT}/tools/board_gen.py"
            --board "${ARG_BOARD_JSON}"
            --sdk "${MSPM0_SDK_DIR}"
            --out "${_gen_dir}"
            --mcu "${MSPM0_DEVICE}"
        RESULT_VARIABLE _gen_res)
    if(NOT _gen_res EQUAL 0)
        message(FATAL_ERROR "board_gen.py failed for ${ARG_BOARD_JSON}")
    endif()

    set(MSPM0_FLASH_STORAGE_PAGE_COUNT 8 CACHE STRING "Reserved 1 KB Flash sectors")
    if(MSPM0_FLASH_STORAGE_PAGE_COUNT LESS 1 OR
            MSPM0_FLASH_STORAGE_PAGE_COUNT GREATER ${_flash_max_pages})
        message(FATAL_ERROR "MSPM0_FLASH_STORAGE_PAGE_COUNT out of range [1..${_flash_max_pages}]")
    endif()
    math(EXPR _flash_store_size "${MSPM0_FLASH_STORAGE_PAGE_COUNT} * 1024")
    math(EXPR _flash_store_start "${_flash_total} - ${_flash_store_size}" OUTPUT_FORMAT HEXADECIMAL)

    # 读取 Robot_def.h 生效配置（优先应用工程 CONFIG_DIR，回退 Lib 默认）。
    set(_robot_def_h "${MSPM0_ROBOT_LIB_ROOT}/Robot/Task/Robot_def.h")
    if(ARG_CONFIG_DIR AND EXISTS "${ARG_CONFIG_DIR}/Robot_def.h")
        set(_robot_def_h "${ARG_CONFIG_DIR}/Robot_def.h")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_robot_def_h}")

    set(ROBOT_BUILD_MODE "" CACHE STRING "Override ROBOT_BUILD_MODE (DEBUG / COMPETITION)")
    set(ROBOT_DEBUG_PROFILE "" CACHE STRING "Override ROBOT_DEBUG_PROFILE (DEFAULT / CHASSIS_OPEN_LOOP / BENCH)")
    set(ROBOT_BENCH_TARGET "" CACHE STRING "Override ROBOT_BENCH_TARGET")

    set(_ovr_flags)
    set(_ovr_defs)
    if(ROBOT_BUILD_MODE STREQUAL "DEBUG" OR ROBOT_BUILD_MODE STREQUAL "0")
        list(APPEND _ovr_flags -DROBOT_BUILD_MODE=0)
        list(APPEND _ovr_defs ROBOT_BUILD_MODE=0)
    elseif(ROBOT_BUILD_MODE STREQUAL "COMPETITION" OR ROBOT_BUILD_MODE STREQUAL "1")
        list(APPEND _ovr_flags -DROBOT_BUILD_MODE=1)
        list(APPEND _ovr_defs ROBOT_BUILD_MODE=1)
    endif()
    if(ROBOT_DEBUG_PROFILE STREQUAL "DEFAULT")
        list(APPEND _ovr_flags -DROBOT_DEBUG_PROFILE=0u)
        list(APPEND _ovr_defs ROBOT_DEBUG_PROFILE=0u)
    elseif(ROBOT_DEBUG_PROFILE STREQUAL "CHASSIS_OPEN_LOOP")
        list(APPEND _ovr_flags -DROBOT_DEBUG_PROFILE=1u)
        list(APPEND _ovr_defs ROBOT_DEBUG_PROFILE=1u)
    elseif(ROBOT_DEBUG_PROFILE STREQUAL "BENCH")
        list(APPEND _ovr_flags -DROBOT_DEBUG_PROFILE=2u)
        list(APPEND _ovr_defs ROBOT_DEBUG_PROFILE=2u)
    endif()
    if(NOT ROBOT_BENCH_TARGET STREQUAL "")
        set(_bm_GPIO 1u)
        set(_bm_PWM 2u)
        set(_bm_UART 3u)
        set(_bm_OLED 4u)
        set(_bm_GRAY 5u)
        set(_bm_ENCODER 6u)
        set(_bm_MOTOR 7u)
        set(_bm_ZDT 8u)
        if(DEFINED _bm_${ROBOT_BENCH_TARGET})
            list(APPEND _ovr_flags -DROBOT_BENCH_TARGET=${_bm_${ROBOT_BENCH_TARGET}})
            list(APPEND _ovr_defs ROBOT_BENCH_TARGET=${_bm_${ROBOT_BENCH_TARGET}})
        else()
            message(FATAL_ERROR "Invalid ROBOT_BENCH_TARGET: ${ROBOT_BENCH_TARGET}")
        endif()
    endif()

    set(_arch_flags -mcpu=cortex-m0plus -march=armv6-m -mthumb -mfloat-abi=soft)
    set(_eff_flags
        ROBOT_CHASSIS_ACTIVE ROBOT_OLED_ACTIVE ROBOT_VOFA_ACTIVE
        ROBOT_CLI_ACTIVE ROBOT_ALARM_ACTIVE ROBOT_IMU_ACTIVE
        ROBOT_VISION_ACTIVE ROBOT_ZDT_ACTIVE ROBOT_BENCH_ACTIVE)
    set(_probe "#include \"${_robot_def_h}\"\n")
    foreach(_f IN LISTS _eff_flags)
        string(APPEND _probe "#if ${_f}\neff_${_f}=1\n#else\neff_${_f}=0\n#endif\n")
    endforeach()
    file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/robot_effective_config.c" "${_probe}")
    separate_arguments(_c_flags_list NATIVE_COMMAND "${CMAKE_C_FLAGS}")
    execute_process(
        COMMAND "${CMAKE_C_COMPILER}" ${_arch_flags} ${_c_flags_list} ${_ovr_flags}
            -D${_mcu_macro} -DBSP_HOST_TEST
            -E -P "${CMAKE_CURRENT_BINARY_DIR}/robot_effective_config.c"
        OUTPUT_VARIABLE _eff_out
        ERROR_VARIABLE _eff_err
        RESULT_VARIABLE _eff_res)
    if(NOT _eff_res EQUAL 0)
        message(FATAL_ERROR "Failed to evaluate ${_robot_def_h}:\n${_eff_err}")
    endif()
    foreach(_f IN LISTS _eff_flags)
        string(REGEX MATCH "eff_${_f}=([01])" _ "${_eff_out}")
        set(${_f}_VAL "${CMAKE_MATCH_1}")
    endforeach()

    message(STATUS "[MSPM0_Robot_Lib] MCU   : ${MSPM0_DEVICE} (Bare-Metal, Zero-SysConfig)")
    message(STATUS "[MSPM0_Robot_Lib] Board : ${ARG_BOARD_JSON}")
    message(STATUS "[MSPM0_Robot_Lib] SDK   : ${MSPM0_SDK_DIR}")

    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        set(_opt_flags -O2 -g)
    else()
        set(_opt_flags -Og -g3)
    endif()
    set(_common_opts
        ${_arch_flags} ${_opt_flags}
        -ffunction-sections -fdata-sections -gstrict-dwarf -Wall -Wextra
        -D${_mcu_macro})

    set(_L "${MSPM0_ROBOT_LIB_ROOT}/Robot")
    add_library(robot_bsp STATIC
        ${_L}/Bsp/bsp_board.c ${_L}/Bsp/bsp_time.c ${_L}/Bsp/bsp_fault.c
        ${_L}/Bsp/bsp_gpio.c ${_L}/Bsp/bsp_pwm.c
        ${_L}/Bsp/bsp_usart_state.c ${_L}/Bsp/bsp_usart.c
        ${_L}/Bsp/bsp_iic.c ${_L}/Bsp/bsp_encoder_decode.c ${_L}/Bsp/bsp_encoder.c
        ${_L}/Bsp/bsp_flash.c ${_L}/Bsp/bsp_init.c)
    target_include_directories(robot_bsp PUBLIC "${_L}/Bsp" "${_gen_dir}")
    target_include_directories(robot_bsp SYSTEM PUBLIC
        "${MSPM0_SDK_DIR}/source"
        "${MSPM0_SDK_DIR}/source/third_party/CMSIS/Core/Include")
    target_compile_definitions(robot_bsp PUBLIC
        BSP_FLASH_TOTAL_SIZE=${_flash_total}
        BSP_FLASH_STORAGE_START_ADDR=${_flash_store_start}
        BSP_FLASH_STORAGE_PAGE_COUNT=${MSPM0_FLASH_STORAGE_PAGE_COUNT})
    target_compile_options(robot_bsp PRIVATE ${_common_opts})

    add_library(robot_core STATIC
        ${_L}/Daemon/daemon.c ${_L}/Message/topic_bus.c
        ${_L}/Lib/user_lib.c ${_L}/Controller/pid/pid.c
        ${_L}/Storage/param_store.c)
    target_include_directories(robot_core PUBLIC
        "${_L}/Daemon" "${_L}/Message" "${_L}/Lib"
        "${_L}/Controller/pid" "${_L}/Storage")
    target_link_libraries(robot_core PUBLIC robot_bsp)
    target_compile_options(robot_core PRIVATE ${_common_opts} -Werror -fno-fast-math -ffp-contract=off)

    add_library(robot_device STATIC
        ${_L}/Device/Motor/motor_driver.c ${_L}/Device/Motor/drv8701e_driver.c
        ${_L}/Device/Motor/tb6612_driver.c ${_L}/Device/Motor/motor.c
        ${_L}/Device/Stepper/zdt_protocol.c ${_L}/Device/Stepper/zdt_port.c
        ${_L}/Device/Stepper/zdt_bus.c ${_L}/Device/Stepper/zdt_motor.c
        ${_L}/Device/IMU/jy901s.c ${_L}/Device/GraySensor/gray_sensor.c
        ${_L}/Device/Vision/vision.c ${_L}/Device/OLED/oled.c
        ${_L}/Device/Key/key.c ${_L}/Device/Indicator/led.c
        ${_L}/Device/Indicator/buzzer.c ${_L}/Device/Servo/servo.c
        ${_L}/Device/Switch/electromagnet.c ${_L}/Device/Switch/photoelectric.c
        ${_L}/Device/Vofa/vofa.c)
    target_include_directories(robot_device PUBLIC
        "${_L}/Device/Motor" "${_L}/Device/Stepper" "${_L}/Device/IMU"
        "${_L}/Device/GraySensor" "${_L}/Device/Vision" "${_L}/Device/OLED"
        "${_L}/Device/Key" "${_L}/Device/Indicator" "${_L}/Device/Servo"
        "${_L}/Device/Switch" "${_L}/Device/Vofa")
    target_link_libraries(robot_device PUBLIC robot_core robot_bsp)
    target_compile_definitions(robot_device PUBLIC ZDT_COMPILED_PLATFORM=ZDT_PLATFORM_CUSTOM)
    target_compile_options(robot_device PRIVATE ${_common_opts})

    set(_task_srcs
        ${_L}/Task/Robot.c ${_L}/Task/cmd/robot_cmd.c
        ${_L}/Task/fault/fault_task.c ${_L}/Task/emulator/debug_probe.c)
    if(ROBOT_CHASSIS_ACTIVE_VAL EQUAL 1)
        list(APPEND _task_srcs ${_L}/Task/chassis/chassis_task.c)
    endif()
    if(ROBOT_OLED_ACTIVE_VAL EQUAL 1)
        list(APPEND _task_srcs ${_L}/Task/display/oled_task.c)
    endif()
    if(ROBOT_CLI_ACTIVE_VAL EQUAL 1)
        list(APPEND _task_srcs ${_L}/Task/cli/cli_task.c)
    endif()
    if(ROBOT_BENCH_ACTIVE_VAL EQUAL 1)
        list(APPEND _task_srcs ${_L}/Task/bench/bench_task.c)
    endif()

    add_library(robot_task STATIC ${_task_srcs})
    # 应用工程 CONFIG_DIR 置前，允许覆写 Robot_def.h / chassis_config.h。
    if(ARG_CONFIG_DIR)
        target_include_directories(robot_task PUBLIC "${ARG_CONFIG_DIR}")
    endif()
    target_include_directories(robot_task PUBLIC
        "${_L}/Task" "${_L}/Task/cmd" "${_L}/Task/fault"
        "${_L}/Task/chassis" "${_L}/Task/emulator"
        "${_L}/Task/display" "${_L}/Task/cli" "${_L}/Task/bench")
    target_link_libraries(robot_task PUBLIC robot_device robot_core robot_bsp)
    target_compile_definitions(robot_task PUBLIC ${_ovr_defs})
    target_compile_options(robot_task PRIVATE ${_common_opts})

    add_executable(${ARG_TARGET}.elf
        ${_L}/Task/main.c
        ${_L}/Bsp/bsp_irq.c
        ${_L}/Bsp/bsp_syscalls.c
        "${_gen_c}"
        "${_startup_file}"
        ${ARG_APP_SOURCES})
    if(ARG_APP_INCLUDE_DIRS)
        target_include_directories(${ARG_TARGET}.elf PRIVATE ${ARG_APP_INCLUDE_DIRS})
    endif()
    target_compile_definitions(${ARG_TARGET}.elf PRIVATE ${_ovr_defs})
    target_compile_options(${ARG_TARGET}.elf PRIVATE ${_common_opts})

    option(BSP_LINK_CHECK "Force-link every library object" OFF)
    if(BSP_LINK_CHECK)
        target_link_libraries(${ARG_TARGET}.elf PRIVATE
            robot_task "-Wl,--whole-archive" robot_device robot_core robot_bsp "-Wl,--no-whole-archive"
            "${_cmsis_dsp_a}" "${_driverlib_a}" m)
    else()
        target_link_libraries(${ARG_TARGET}.elf PRIVATE
            robot_task robot_device robot_core robot_bsp
            "${_cmsis_dsp_a}" "${_driverlib_a}" m)
    endif()

    target_link_options(${ARG_TARGET}.elf PRIVATE
        ${_arch_flags} -nostartfiles -static -Wl,--gc-sections
        "-Wl,-T,${_linker_lds}"
        "-Wl,--defsym=__bsp_flash_storage_start=${_flash_store_start}"
        "-Wl,-T,${MSPM0_ROBOT_LIB_ROOT}/cmake/flash_storage_guard.lds"
        "-Wl,-Map,${CMAKE_CURRENT_BINARY_DIR}/${ARG_TARGET}.map"
        --specs=nano.specs --specs=nosys.specs)

    add_custom_command(TARGET ${ARG_TARGET}.elf POST_BUILD
        COMMAND "${CMAKE_SIZE}" $<TARGET_FILE:${ARG_TARGET}.elf>
        COMMAND "${CMAKE_OBJCOPY}" -O ihex
            -R .vtable -R .TrimTable -R .BCRConfig -R .BSLConfig -R .DataBank
            $<TARGET_FILE:${ARG_TARGET}.elf> "${CMAKE_CURRENT_BINARY_DIR}/${ARG_TARGET}.hex"
        COMMAND "${CMAKE_OBJCOPY}" -O binary -S
            -R .vtable -R .TrimTable -R .BCRConfig -R .BSLConfig -R .DataBank
            $<TARGET_FILE:${ARG_TARGET}.elf> "${CMAKE_CURRENT_BINARY_DIR}/${ARG_TARGET}.bin"
        VERBATIM)

    if(OPENOCD_EXE AND EXISTS "${OPENOCD_EXE}")
        set(_ocd_s)
        if(OPENOCD_SCRIPTS_DIR AND EXISTS "${OPENOCD_SCRIPTS_DIR}")
            list(APPEND _ocd_s -s "${OPENOCD_SCRIPTS_DIR}")
        endif()
        add_custom_target(probe
            COMMAND "${OPENOCD_EXE}" ${_ocd_s} -f "${_ocd_dap}" -c "init" -c "targets" -c "shutdown"
            USES_TERMINAL)
        add_custom_target(flash
            COMMAND "${OPENOCD_EXE}" ${_ocd_s} -f "${_ocd_dap}"
                -c "program $<TARGET_FILE:${ARG_TARGET}.elf> verify reset exit"
            DEPENDS ${ARG_TARGET}.elf USES_TERMINAL
            COMMENT "Fast-flashing ${MSPM0_DEVICE} via CMSIS-DAP")
        add_custom_target(erase
            COMMAND "${OPENOCD_EXE}" ${_ocd_s} -f "${_ocd_dap}"
                -c "init" -c "mspm0_mass_erase" -c "shutdown"
            USES_TERMINAL
            COMMENT "Mass erasing ${MSPM0_DEVICE} via CMSIS-DAP")
        add_custom_target(recover
            COMMAND "${OPENOCD_EXE}" ${_ocd_s} -f "${_ocd_dap}"
                -c "init" -c "mspm0_factory_reset" -c "shutdown"
            USES_TERMINAL
            COMMENT "Factory-resetting locked ${MSPM0_DEVICE} via DSSM (requires NRST)")
        add_custom_target(flash-xds110
            COMMAND "${OPENOCD_EXE}" ${_ocd_s} -f "${_ocd_xds}"
                -c "program $<TARGET_FILE:${ARG_TARGET}.elf> verify reset exit"
            DEPENDS ${ARG_TARGET}.elf USES_TERMINAL)
    endif()
endfunction()
