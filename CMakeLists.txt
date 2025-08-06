# cmake version
cmake_minimum_required(VERSION 3.13)

# include the sdk.cmake file
include(pico_sdk_import.cmake)

# give the project a name (anything you want)
project(pico_sdr C CXX ASM)

# initialize the sdk
pico_sdk_init()

add_executable(pico_sdr)

# must match with executable name and source file names
target_sources(pico_sdr PRIVATE main.c audio.c adc_engine.c)

# must match with executable name
target_link_libraries(pico_sdr PRIVATE pico_stdlib pico_bootsel_via_double_reset hardware_i2c hardware_pwm hardware_dma hardware_adc hardware_timer)

# must match with executable name
pico_add_extra_outputs(pico_sdr)
