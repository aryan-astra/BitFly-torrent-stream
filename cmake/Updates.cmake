option(BITFLY_VELOPACK "Enable native updates for Velopack installations" OFF)
option(BITFLY_STORE "Build exclusively for Microsoft Store distribution" OFF)
if(BITFLY_STORE AND BITFLY_VELOPACK)
  message(FATAL_ERROR "Store builds cannot include the Velopack updater")
endif()

if(BITFLY_STORE)
  target_compile_definitions(bitfly_platform PRIVATE BITFLY_STORE)
  # The packaging script checks this against the actual staged executable.
  install(CODE [[
    file(SHA256 "${CMAKE_INSTALL_PREFIX}/BitFly.exe" executable_hash)
    file(WRITE "${CMAKE_INSTALL_PREFIX}/.bitfly-store" "${executable_hash}")
  ]])
endif()
if(NOT BITFLY_VELOPACK)
  return()
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "BitFly's Velopack packages target Windows x64 and ARM64")
endif()
set(arch "${CMAKE_SYSTEM_PROCESSOR}")
if(CMAKE_VS_PLATFORM_NAME)
  set(arch "${CMAKE_VS_PLATFORM_NAME}")
endif()
string(TOLOWER "${arch}" arch)
if(arch MATCHES "^(amd64|x86_64|x64)$")
  set(arch x64)
elseif(arch MATCHES "^(arm64|aarch64)$")
  set(arch arm64)
else()
  message(FATAL_ERROR "Unsupported Velopack architecture: ${arch}")
endif()

# Extract only the native header, DLL and its import library. Do not run any
# third-party setup scripts or configure another project's build.
set(BITFLY_VELOPACK_ARCHIVE "" CACHE FILEPATH "Offline copy of velopack_libc_1.2.161.zip")
set(sdk "${CMAKE_CURRENT_BINARY_DIR}/_deps/velopack-1.2.161")
set(archive "${BITFLY_VELOPACK_ARCHIVE}")
set(digest 31de8f2cf05a47bd5328a9f98b0c41aec1582156f6075f1058b26941f7f17c20)
if(NOT archive)
  set(archive "${sdk}/velopack_libc_1.2.161.zip")
  file(DOWNLOAD
    "https://github.com/velopack/velopack/releases/download/1.2.161/velopack_libc_1.2.161.zip"
    "${archive}" EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON TIMEOUT 180)
else()
  file(SHA256 "${archive}" actual)
  if(NOT actual STREQUAL digest)
    message(FATAL_ERROR "The native Velopack SDK archive failed SHA-256 verification")
  endif()
endif()
set(dll "lib/velopack_libc_win_${arch}_msvc.dll")
file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${sdk}"
  PATTERNS include/Velopack.h "${dll}" "${dll}.lib")
target_compile_definitions(bitfly_platform PRIVATE BITFLY_VELOPACK)
target_include_directories(bitfly_platform PRIVATE "${sdk}/include")
target_sources(bitfly_platform PRIVATE src/app/VelopackUpdate.cpp src/app/VelopackUpdate.h)
if(TARGET services_tests)
  target_compile_definitions(services_tests PRIVATE BITFLY_VELOPACK)
  target_include_directories(services_tests PRIVATE "${sdk}/include")
endif()
target_link_libraries(bitfly_platform PRIVATE "${sdk}/${dll}.lib")
# The import library names the DLL without the SDK archive's platform suffix.
add_custom_target(bitfly_update_runtime
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:BitFly>"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${sdk}/${dll}" "$<TARGET_FILE_DIR:BitFly>/velopack_libc.dll" VERBATIM)
add_dependencies(bitfly_platform bitfly_update_runtime)
install(FILES "${sdk}/${dll}" DESTINATION . RENAME velopack_libc.dll)
