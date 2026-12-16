# Copyright (c) 2026 Guillaume Galasso
# SPDX-License-Identifier: Apache-2.0
#
# Device application: the composition root. It builds main.cpp, which creates
# the adapters and wires them into the core.

cmake_minimum_required(VERSION 3.28.0)

# Loads Zephyr and its build system; creates the "app" target that holds the
# application sources. The name of the target is always "app", whatever the
# project name.
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(app)

set(EF_APP_DIR ${CMAKE_CURRENT_SOURCE_DIR})
include(${EF_APP_DIR}/app.cmake)
