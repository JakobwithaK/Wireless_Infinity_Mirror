# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(blinky_ble)

target_sources(app PRIVATE 
    src/main.c
    src/bt.c
    src/modes.c
    src/color_utils.c
    src/config.c
    src/batt.c
    src/pm.c
    src/common.c
)
