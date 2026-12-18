cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME RION)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    Core/APP/pusher.c
    Core/Modules/led.c
    Core/Modules/motor.c
    Core/Modules/protocol.c
    Core/Modules/watchdog.c
    Core/Modules/can_comm.c
    Core/BSP/board.c
    Core/BSP/can_bus.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    Core
    Core/APP
    Core/Modules
    Core/BSP
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# -----------------------------------------------------------------------------
# Build artifacts and J-Link flashing
# -----------------------------------------------------------------------------

# Generate .hex and .bin next to the .elf, and print the memory usage.
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            $<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/${CMAKE_PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            $<TARGET_FILE_DIR:${CMAKE_PROJECT_NAME}>/${CMAKE_PROJECT_NAME}.bin
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
    VERBATIM
)

# J-Link settings. Override on the CMake command line if needed, e.g.:
#   cmake --preset Debug -DJLINK_SPEED=1000
set(JLINK_DEVICE "STM32F103C8" CACHE STRING "J-Link device name")
set(JLINK_SPEED "4000" CACHE STRING "J-Link SWD speed in kHz")

find_program(JLINK_EXECUTABLE NAMES JLink.exe JLink)
if(JLINK_EXECUTABLE)
    configure_file(
        ${CMAKE_SOURCE_DIR}/cmake/jlink-flash.jlink.in
        ${CMAKE_BINARY_DIR}/jlink-flash.jlink
        @ONLY
    )

    add_custom_target(flash
        COMMAND ${JLINK_EXECUTABLE} -NoGui 1 -CommanderScript ${CMAKE_BINARY_DIR}/jlink-flash.jlink
        DEPENDS ${CMAKE_PROJECT_NAME}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        USES_TERMINAL
        COMMENT "Flashing ${CMAKE_PROJECT_NAME}.elf via J-Link (SWD)"
        VERBATIM
    )
else()
    message(WARNING "JLink.exe not found: the 'flash' target is not available")
endif()
