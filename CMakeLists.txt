cmake_minimum_required(VERSION 3.24)
project(BitFly VERSION 1.0.5 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(MSVC)
  add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()
if(POLICY CMP0167)
  cmake_policy(SET CMP0167 OLD)
  set(CMAKE_POLICY_DEFAULT_CMP0167 OLD)
endif()
foreach(policy CMP0144 CMP0183)
  if(POLICY ${policy})
    set(CMAKE_POLICY_DEFAULT_${policy} NEW)
  endif()
endforeach()
include(CTest)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network Sql Test ShaderTools)
qt_standard_project_setup(REQUIRES 6.8)

set(BITFLY_LIBTORRENT_SOURCE "" CACHE PATH "Optional libtorrent 2.0.11 source checkout")
set(BITFLY_BOOST_ROOT "" CACHE PATH "Optional Boost 1.86.0 source root")
if(BITFLY_BOOST_ROOT)
  set(BOOST_ROOT "${BITFLY_BOOST_ROOT}")
  set(Boost_NO_BOOST_CMAKE ON)
endif()
if(BITFLY_LIBTORRENT_SOURCE)
  set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
  set(build_tests OFF CACHE BOOL "" FORCE)
  set(build_examples OFF CACHE BOOL "" FORCE)
  set(build_tools OFF CACHE BOOL "" FORCE)
  add_subdirectory("${BITFLY_LIBTORRENT_SOURCE}" external/libtorrent EXCLUDE_FROM_ALL)
  if(MINGW)
    # MinGW can free emulated TLS before seed_seq's destructor runs on thread exit.
    # Keep the per-thread generator, but destroy the seed during initialization.
    set(random_source "${BITFLY_LIBTORRENT_SOURCE}/src/random.cpp")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${random_source}")
    file(READ "${random_source}" random_code)
    string(REGEX REPLACE
      "thread_local static std::seed_seq seed[^;]*;[ \t\r\n]+thread_local static std::mt19937 rng\\(seed\\);"
      "thread_local static std::mt19937 rng = [&] { std::seed_seq seed({dev(), dev(), dev(), dev()}); return std::mt19937(seed); }();"
      random_fixed "${random_code}")
    if(NOT random_fixed STREQUAL random_code)
      file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/random-mingw.cpp" CONTENT "@random_fixed@" @ONLY)
      set_source_files_properties("${random_source}" TARGET_DIRECTORY torrent-rasterbar PROPERTIES HEADER_FILE_ONLY TRUE)
      target_sources(torrent-rasterbar PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/random-mingw.cpp")
    endif()
  endif()
  set(BITFLY_TORRENT_TARGET torrent-rasterbar)
else()
  find_package(LibtorrentRasterbar 2.0.11 CONFIG REQUIRED)
  set(BITFLY_TORRENT_TARGET LibtorrentRasterbar::torrent-rasterbar)
endif()
add_library(bitfly_stream STATIC src/stream/HttpServer.cpp src/stream/HttpServer.h)
target_include_directories(bitfly_stream PUBLIC src)
target_link_libraries(bitfly_stream PUBLIC Qt6::Core Qt6::Network)
add_library(bitfly_torrent STATIC src/torrent/TorrentEngine.cpp src/torrent/TorrentEngine.h
    src/torrent/StreamingDisk.cpp)
add_library(bitfly_rules STATIC src/torrent/StreamingRules.cpp)
target_include_directories(bitfly_rules PUBLIC src)
target_link_libraries(bitfly_rules PUBLIC Qt6::Core)
target_include_directories(bitfly_torrent PUBLIC src)
target_link_libraries(bitfly_torrent PUBLIC bitfly_rules Qt6::Core Qt6::Network ${BITFLY_TORRENT_TARGET})
add_library(bitfly_platform STATIC src/app/Platform.cpp src/app/SessionStore.cpp
    src/app/SubtitleTracks.cpp src/app/SubtitleTracks.h
    src/app/SubtitleService.cpp src/app/SubtitleService.h
    src/app/ThumbnailArt.cpp src/app/ThumbnailArt.h
    src/app/PosterService.cpp src/app/PosterService.h
    src/app/PreviewCapture.cpp src/app/PreviewCapture.h
    src/app/SearchService.cpp src/app/SearchService.h
    src/app/UpdateService.cpp src/app/UpdateService.h
    src/app/NetworkAssistant.cpp src/app/NetworkAssistant.h)
target_include_directories(bitfly_platform PUBLIC src src/app)
target_link_libraries(bitfly_platform PUBLIC Qt6::Core Qt6::Gui Qt6::Sql Qt6::Network)
if(WIN32)
  target_link_libraries(bitfly_platform PRIVATE crypt32 ole32 shell32)
endif()
add_library(bitfly_app STATIC src/app/ApplicationController.cpp src/app/ApplicationController.h)
target_compile_definitions(bitfly_app PRIVATE BITFLY_VERSION="${PROJECT_VERSION}")
target_link_libraries(bitfly_app PUBLIC bitfly_stream bitfly_torrent bitfly_platform Qt6::Gui Qt6::Network)
function(bitfly_add_sounds target)
  target_sources(${target} PRIVATE src/app/InteractionSound.cpp)
  target_include_directories(${target} PRIVATE src)
  qt_add_resources(${target} interaction_sounds PREFIX "/" FILES
      sounds/press.wav sounds/select.wav sounds/back.wav sounds/confirm.wav
      sounds/error.wav sounds/light.wav sounds/dark.wav sounds/tick.wav)
endfunction()
qt_add_executable(BitFly WIN32 src/main.cpp src/app/ThemeChime.h src/app/ThemeChime.cpp)
bitfly_add_sounds(BitFly)
if(MINGW)
  foreach(target BitFly bitfly_app bitfly_platform bitfly_torrent bitfly_rules bitfly_stream)
    target_compile_options(${target} PRIVATE "$<$<CONFIG:Release>:-Os>")
  endforeach()
  target_link_options(BitFly PRIVATE "$<$<CONFIG:Release,MinSizeRel>:-s>")
endif()
target_include_directories(BitFly PRIVATE packaging)
qt_add_resources(BitFly branding PREFIX "/branding" BASE packaging FILES packaging/BitFly.ico)
qt_add_resources(BitFly release_notes PREFIX "/" FILES CHANGELOG.md)
target_compile_definitions(BitFly PRIVATE BITFLY_VERSION="${PROJECT_VERSION}")
target_link_libraries(BitFly PRIVATE bitfly_app Qt6::Quick Qt6::QuickControls2)
file(GLOB BITFLY_QML CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "qml/*.qml" "qml/*.js")
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
qt_add_qml_module(BitFly URI BitFly VERSION 1.0 QML_FILES ${BITFLY_QML}
    RESOURCES qml/assets/bitfly-mark.png)
qt_add_shaders(BitFly "bitfly_glass"
    PREFIX "/"
    FILES shaders/sky.frag shaders/glass.frag)
# Shared Qt loads plugins at runtime. package.ps1 scans qml/ with windeployqt.
get_target_property(qt_core_type Qt6::Core TYPE)
if(qt_core_type STREQUAL "SHARED_LIBRARY")
  set_property(TARGET BitFly PROPERTY QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
endif()
if(WIN32)
  target_sources(BitFly PRIVATE packaging/BitFly.rc)
  target_link_libraries(BitFly PRIVATE d3d11 dwmapi ole32)
endif()
if(BUILD_TESTING)
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/test-results")
  foreach(suite http torrent app poster subtitle renderer integration)
    qt_add_executable(${suite}_tests tests/${suite}_tests.cpp)
    set_target_properties(${suite}_tests PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(${suite}_tests PRIVATE Qt6::Test)
    if(suite STREQUAL "http")
      target_link_libraries(${suite}_tests PRIVATE bitfly_stream)
    elseif(suite STREQUAL "torrent")
      target_link_libraries(${suite}_tests PRIVATE bitfly_rules)
    elseif(suite STREQUAL "app" OR suite STREQUAL "poster" OR suite STREQUAL "subtitle")
      target_link_libraries(${suite}_tests PRIVATE bitfly_platform Qt6::Gui)
    elseif(suite STREQUAL "renderer")
      bitfly_add_sounds(${suite}_tests)
      target_link_libraries(${suite}_tests PRIVATE Qt6::Core)
    else()
      target_link_libraries(${suite}_tests PRIVATE bitfly_stream bitfly_torrent)
    endif()
    if(suite STREQUAL "integration")
      add_test(NAME integration COMMAND integration_tests
        realLibtorrentStreamsRangesAndRestores:v1
        realLibtorrentStreamsRangesAndRestores:v1magnet
        realLibtorrentStreamsRangesAndRestores:v2
        realLibtorrentStreamsRangesAndRestores:hybrid
        -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/integration.txt,txt" -o -,txt)
    else()
      add_test(NAME ${suite} COMMAND ${suite}_tests
        -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/${suite}.txt,txt" -o -,txt)
    endif()
    set_tests_properties(${suite} PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endforeach()
  set_tests_properties(integration PROPERTIES TIMEOUT 300)
  add_test(NAME recovery COMMAND integration_tests
    realLibtorrentStreamsRangesAndRestores:v1-corrupt-resume
    realLibtorrentStreamsRangesAndRestores:v2-corrupt-resume
    realLibtorrentStreamsRangesAndRestores:v1-quota
    realLibtorrentStreamsRangesAndRestores:v1-saver
    realLibtorrentStreamsRangesAndRestores:v2-saver
    -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/recovery.txt,txt" -o -,txt)
  set_tests_properties(recovery PROPERTIES TIMEOUT 300 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  add_test(NAME lifecycle COMMAND integration_tests
    retriesFailedSeederBind
    metadataBeforeSelection
    reopensRetainedDataWithTheSameIdAndCanRecreatePurgedId
    restoresActiveSessionsFromTheirOriginalStorageRoot
    storageRootChangesKeepOldRootsManagedForSafePurge
    -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/lifecycle.txt,txt" -o -,txt)
  # Both multi-file cases may need a reconnect to the single loopback seeder.
  set_tests_properties(lifecycle PROPERTIES TIMEOUT 210 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  qt_add_executable(services_tests tests/services_tests.cpp)
  target_link_libraries(services_tests PRIVATE bitfly_platform Qt6::Test)
  add_test(NAME services COMMAND services_tests
    -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/services.txt,txt" -o -,txt)
  set_tests_properties(services PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  qt_add_executable(controller_tests tests/controller_tests.cpp)
  target_link_libraries(controller_tests PRIVATE bitfly_app Qt6::Test)
  add_test(NAME controller COMMAND controller_tests
    -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/controller.txt,txt" -o -,txt)
  set_tests_properties(controller PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  qt_add_executable(preview_tests tests/preview_tests.cpp)
  target_link_libraries(preview_tests PRIVATE bitfly_app Qt6::Test)
  target_compile_definitions(preview_tests PRIVATE BITFLY_PREVIEW_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/preview.avi")
  option(BITFLY_TEST_INSTALLED_VLC "Run the real installed-VLC preview test" OFF)
  if(BITFLY_TEST_INSTALLED_VLC)
    add_test(NAME previews COMMAND preview_tests
      -o "${CMAKE_CURRENT_BINARY_DIR}/test-results/previews.txt,txt" -o -,txt)
    set_tests_properties(previews PROPERTIES TIMEOUT 240 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  endif()
  qt_add_executable(qml_smoke tests/qml_smoke.cpp)
  qt_add_resources(qml_smoke test_release_notes PREFIX "/" FILES CHANGELOG.md)
  if(qt_core_type STREQUAL "SHARED_LIBRARY")
    set_property(TARGET qml_smoke PROPERTY QT_QML_MODULE_NO_IMPORT_SCAN TRUE)
  endif()
  target_link_libraries(qml_smoke PRIVATE bitfly_platform Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Test)
  target_compile_definitions(qml_smoke PRIVATE BITFLY_QML_MAIN="${CMAKE_CURRENT_SOURCE_DIR}/qml/Main.qml"
    BITFLY_VERSION="${PROJECT_VERSION}")
  add_test(NAME qml_smoke COMMAND qml_smoke)
  set_tests_properties(qml_smoke PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  add_test(NAME qml_search COMMAND qml_smoke --scenario=search --page=Search)
  add_test(NAME qml_large_library COMMAND qml_smoke --scenario=large-library)
  add_test(NAME qml_fan COMMAND qml_smoke --scenario=shelf --dark)
  add_test(NAME qml_dock_theme COMMAND qml_smoke --scenario=empty --dark --width=800 --height=520)
  add_test(NAME qml_files COMMAND qml_smoke --scenario=files --width=800 --height=520)
  set_tests_properties(qml_files PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  set_tests_properties(qml_search qml_large_library qml_dock_theme qml_fan PROPERTIES TIMEOUT 60 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  set_target_properties(services_tests controller_tests preview_tests qml_smoke
    PROPERTIES WIN32_EXECUTABLE FALSE)
endif()
install(TARGETS BitFly RUNTIME DESTINATION .)
include(cmake/Updates.cmake)
install(FILES LICENSE THIRD_PARTY_NOTICES.md README.md DESTINATION .)
