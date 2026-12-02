# Registered by DemoApps/AI-generated/CMakeLists.txt.
if(NOT EVE_APPS_GRAPHICS STREQUAL "EVE_GRAPHICS_IDM2040")
  message(STATUS "evehicle requires IDM2040-7A / BT817 (EVE_GRAPHICS_IDM2040); skipping")
  return()
endif()
if(NOT IS_PLATFORM_RP2040 AND NOT IS_PLATFORM_EMULATOR)
  message(STATUS "evehicle supports RP2040 and Windows x64 emulator; skipping")
  return()
endif()
if(IS_PLATFORM_EMULATOR AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(STATUS "evehicle emulator requires the bundled x64 API 19; skipping")
  return()
endif()
# Master gate overrides cached child options, so OFF is a reliable A/B baseline.
option(EVEHICLE_FAST_BOOT "Enable startup speedup countermeasures" ON)
option(EVEHICLE_HOST_ASSETS "Speedup: load the lossless Pico asset cache" ON)
option(EVEHICLE_DEFER_BOOT_LOGS "Speedup: postpone healthy startup logs until first picture" ON)
option(EVEHICLE_USB_NONBLOCKING "Speedup: prevent USB logging from blocking the application" ON)
foreach(feature HOST_ASSETS DEFER_BOOT_LOGS USB_NONBLOCKING)
  set(evehicle_${feature} OFF)
  if(EVEHICLE_FAST_BOOT AND EVEHICLE_${feature})
    set(evehicle_${feature} ON)
  endif()
endforeach()
message(STATUS "evehicle startup: FAST_BOOT=${EVEHICLE_FAST_BOOT}, effective HOST_ASSETS=${evehicle_HOST_ASSETS}, DEFER_BOOT_LOGS=${evehicle_DEFER_BOOT_LOGS}, USB_NONBLOCKING=${evehicle_USB_NONBLOCKING}")
add_executable(evehicle Src/evehicle.c)
target_compile_definitions(evehicle PRIVATE
  EVEHICLE_FAST_BOOT=$<BOOL:${EVEHICLE_FAST_BOOT}>
  EVEHICLE_HOST_ASSETS=$<BOOL:${evehicle_HOST_ASSETS}>
  EVEHICLE_DEFER_BOOT_LOGS=$<BOOL:${evehicle_DEFER_BOOT_LOGS}>
  EVEHICLE_USB_NONBLOCKING=$<BOOL:${evehicle_USB_NONBLOCKING}>)
if(evehicle_HOST_ASSETS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(evehicle_asset_source "${CMAKE_CURRENT_BINARY_DIR}/evehicle_host_assets.c")
  add_custom_command(OUTPUT "${evehicle_asset_source}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/Project/embed_assets.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/Assets/evehicle_asset_bundle.bin" "${evehicle_asset_source}"
    DEPENDS Project/embed_assets.py Assets/evehicle_asset_bundle.bin
    VERBATIM)
  target_sources(evehicle PRIVATE "${evehicle_asset_source}")
endif()
target_include_directories(evehicle PRIVATE Hdr)
target_link_libraries(evehicle eve_hal)
if(IS_PLATFORM_RP2040)
  pico_enable_stdio_uart(evehicle 1)
  pico_enable_stdio_usb(evehicle 1)
  if(evehicle_USB_NONBLOCKING)
    target_compile_definitions(evehicle PRIVATE PICO_STDIO_USB_STDOUT_TIMEOUT_US=0)
  endif() # OFF uses Pico SDK's normal USB stdout timeout.
  pico_add_extra_outputs(evehicle)
elseif(IS_PLATFORM_EMULATOR)
  # Match the shared HAL DLL deployment directory for multi-config generators.
  set_target_properties(evehicle PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<CONFIG>")
  add_custom_command(TARGET evehicle POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_CURRENT_SOURCE_DIR}/Assets/evehicle_asset_bundle.bin"
      "$<TARGET_FILE_DIR:evehicle>/__Flash.bin")
endif()

if(IS_PLATFORM_EMULATOR)
  enable_testing()
  add_test(NAME evehicle_self_test COMMAND $<TARGET_FILE:evehicle> --self-test)
  add_test(NAME evehicle_smoke COMMAND $<TARGET_FILE:evehicle> --smoke)
  set_tests_properties(evehicle_self_test evehicle_smoke PROPERTIES
    WORKING_DIRECTORY "$<TARGET_FILE_DIR:evehicle>" TIMEOUT 20)
  set_tests_properties(evehicle_smoke PROPERTIES ENVIRONMENT "EVEHICLE_EMU_CAPTURE=1")
endif()
