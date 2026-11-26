cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2350)
set(PICO_BOARD pico2)   # carte generique RP2350 ; le GEEK a 16 Mo de flash, 4 Mo suffisent ici

include(pico_sdk_import.cmake)   # a copier depuis $PICO_SDK_PATH/external/

project(vampire C CXX ASM)
set(CMAKE_C_STANDARD 11)

pico_sdk_init()

add_executable(vampire main.c display.c)
pico_generate_pio_header(vampire ${CMAKE_CURRENT_LIST_DIR}/capture.pio)

target_link_libraries(vampire pico_stdlib hardware_pio hardware_dma hardware_clocks hardware_vreg)

pico_enable_stdio_usb(vampire 1)
pico_enable_stdio_uart(vampire 0)
pico_add_extra_outputs(vampire)
