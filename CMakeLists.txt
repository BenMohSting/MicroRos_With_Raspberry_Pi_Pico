cmake_minimum_required(VERSION 3.12)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(pico_micro_ros_example C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

#add_compile_definitions(SYS_CLK_MHZ=302)

pico_sdk_init()

link_directories(
    libmicroros
)
add_executable(pico_micro_ros_example
    pico_micro_ros_example.c
    pico_uart_transport.c
)

# Enable USB stdio and disable UART stdio
pico_enable_stdio_usb(pico_micro_ros_example 1)
pico_enable_stdio_uart(pico_micro_ros_example 0)

# target_compile_definitions(pico_micro_ros_example PRIVATE
#     #PICO_FLASH_SPI_CLKDIV=16
#     PLL_SYS_VCO_FREQ_HZ=1110000000
#     PLL_SYS_POSTDIV1=4
#     PLL_SYS_POSTDIV2=1
#     #SYS_CLK_MHZ=260
# )
target_link_libraries(pico_micro_ros_example
    pico_stdlib
    hardware_i2c
    microros
)

target_include_directories(pico_micro_ros_example PUBLIC
    libmicroros/include
)

SET(CMAKE_C_FLAGS  "${CMAKE_C_FLAGS} -ffunction-sections -fdata-sections")
SET(CMAKE_CXX_FLAGS  "${CMAKE_CXX_FLAGS} -ffunction-sections -fdata-sections")

# Configure Pico
pico_enable_stdio_usb(pico_micro_ros_example 1)
pico_enable_stdio_uart(pico_micro_ros_example 0)
add_compile_definitions(PICO_UART_ENABLE_CRLF_SUPPORT=0)
add_compile_definitions(PICO_STDIO_ENABLE_CRLF_SUPPORT=0)
add_compile_definitions(PICO_STDIO_DEFAULT_CRLF=0)

# Generate UF2
pico_add_extra_outputs(pico_micro_ros_example)