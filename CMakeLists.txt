cmake_minimum_required(VERSION 3.16)
project(dsrect CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Put the .so directly into build/
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

find_package(PkgConfig REQUIRED)
pkg_check_modules(GST REQUIRED gstreamer-1.0 gstreamer-video-1.0 glib-2.0 gobject-2.0)

include_directories(
  ${GST_INCLUDE_DIRS}
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)
link_directories(${GST_LIBRARY_DIRS})
add_definitions(${GST_CFLAGS_OTHER})

# Define PACKAGE for GST_PLUGIN_DEFINE
add_compile_definitions(PACKAGE="dsrect")

add_library(dsrect MODULE
  src/dsrect.cpp
  src/plugin.cpp
)

target_link_libraries(dsrect
  ${GST_LIBRARIES}
)

#making it libgst<name> so gstreamer autodiscover it
set_target_properties(dsrect PROPERTIES
  OUTPUT_NAME "gstdsrect"
  PREFIX "lib"
)
