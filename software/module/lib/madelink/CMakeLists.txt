add_subdirectory(../../../common/madelink/ ${CMAKE_BINARY_DIR}/module/madelink)

set(OPENFLAP_MADELINK_LOG_LEVEL "2" CACHE STRING
    "Madelink log threshold (0=error, 1=warning, 2=info, 3=debug)")
set_property(CACHE OPENFLAP_MADELINK_LOG_LEVEL PROPERTY STRINGS 0 1 2 3)

if(NOT OPENFLAP_MADELINK_LOG_LEVEL MATCHES "^[0-3]$")
    message(FATAL_ERROR "OPENFLAP_MADELINK_LOG_LEVEL must be between 0 (error) and 3 (debug)")
endif()

target_compile_definitions(madelink_node PRIVATE MDL_LOG_LEVEL=${OPENFLAP_MADELINK_LOG_LEVEL})
target_compile_definitions(madelink_master PRIVATE MDL_LOG_LEVEL=${OPENFLAP_MADELINK_LOG_LEVEL})