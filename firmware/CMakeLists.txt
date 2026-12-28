cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/src")

# Versionsnummer aus src/version.h ins App-Image übernehmen.  Sonst nimmt
# ESP-IDF version.txt (nur MAJOR.MINOR), und OTA-Log/-Antwort zeigen eine
# andere Version als WebUI und mDNS.
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/src/version.h" _rfnethm_ver
     REGEX "^#define FW_VERSION_STRING")
string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" PROJECT_VER "${_rfnethm_ver}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(rfnethm)
