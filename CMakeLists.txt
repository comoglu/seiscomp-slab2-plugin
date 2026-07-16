cmake_minimum_required(VERSION 3.14)
project(seiscomp-slab2-plugin CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# SeisComP installation root
# ---------------------------------------------------------------------------
if(NOT SEISCOMP_ROOT)
    if(DEFINED ENV{SEISCOMP_ROOT})
        set(SEISCOMP_ROOT "$ENV{SEISCOMP_ROOT}")
    else()
        set(SEISCOMP_ROOT "/opt/seiscomp")
    endif()
endif()

message(STATUS "SeisComP root: ${SEISCOMP_ROOT}")

find_path(SC_INCLUDE_DIR seiscomp/core/baseobject.h
    PATHS "${SEISCOMP_ROOT}/include"
    NO_DEFAULT_PATH
    REQUIRED)

find_library(SC_CORE_LIB seiscomp_core
    PATHS "${SEISCOMP_ROOT}/lib"
    NO_DEFAULT_PATH
    REQUIRED)

# ---------------------------------------------------------------------------
# Plugin target
# ---------------------------------------------------------------------------
add_library(slab2depthlookup MODULE
    slab2depthlookup.cpp
)

target_include_directories(slab2depthlookup PRIVATE
    ${SC_INCLUDE_DIR}
)

target_link_libraries(slab2depthlookup PRIVATE
    ${SC_CORE_LIB}
)

set_target_properties(slab2depthlookup PROPERTIES PREFIX "")

# ---------------------------------------------------------------------------
# Install
# ---------------------------------------------------------------------------
install(TARGETS slab2depthlookup
    LIBRARY DESTINATION "${SEISCOMP_ROOT}/share/plugins"
)

install(FILES
    descriptions/global_slab2depthlookup.xml
    DESTINATION "${SEISCOMP_ROOT}/etc/descriptions"
)

message(STATUS "Install prefix: ${SEISCOMP_ROOT}")
message(STATUS "  plugin  → ${SEISCOMP_ROOT}/share/plugins/slab2depthlookup.so")
message(STATUS "  config  → ${SEISCOMP_ROOT}/etc/descriptions/global_slab2depthlookup.xml")
