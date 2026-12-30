cmake_minimum_required(VERSION 3.22)

project(WinAmpSharp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Concurrent Network Test)
find_package(PkgConfig REQUIRED)
find_package(LibVLC REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil)

add_library(winampsharp_core
    src/media/MediaProbe.cpp
    src/media/MediaProbe.hpp
    src/media/YoutubeResolver.cpp
    src/media/YoutubeResolver.hpp
    src/playback/VlcEngine.cpp
    src/playback/VlcEngine.hpp
    src/playlist/PlaylistModel.cpp
    src/playlist/PlaylistModel.hpp
    src/util/TimeFormat.cpp
    src/util/TimeFormat.hpp
)

target_include_directories(winampsharp_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(winampsharp_core
    PUBLIC
        Qt6::Core
        LibVLC::LibVLC
        PkgConfig::FFMPEG
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(winampsharp_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(winampsharp
    src/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.hpp
    src/app/SeekSlider.cpp
    src/app/SeekSlider.hpp
    resources/resources.qrc
)

target_link_libraries(winampsharp
    PRIVATE
        winampsharp_core
        Qt6::Widgets
        Qt6::Concurrent
        Qt6::Network
)
target_compile_definitions(winampsharp PRIVATE APP_VERSION="${PROJECT_VERSION}")

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(winampsharp PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(playlist_model_test tests/PlaylistModelTest.cpp)
    target_link_libraries(playlist_model_test PRIVATE winampsharp_core Qt6::Test)
    add_test(NAME playlist_model_test COMMAND playlist_model_test)

    add_executable(time_format_test tests/TimeFormatTest.cpp)
    target_link_libraries(time_format_test PRIVATE winampsharp_core Qt6::Test)
    add_test(NAME time_format_test COMMAND time_format_test)

    add_executable(media_probe_test tests/MediaProbeTest.cpp)
    target_link_libraries(media_probe_test PRIVATE winampsharp_core Qt6::Test)
    add_test(NAME media_probe_test COMMAND media_probe_test)

    add_executable(vlc_engine_test tests/VlcEngineTest.cpp)
    target_link_libraries(vlc_engine_test PRIVATE winampsharp_core Qt6::Test)
    add_test(NAME vlc_engine_test COMMAND vlc_engine_test)

    add_executable(youtube_resolver_test tests/YoutubeResolverTest.cpp)
    target_link_libraries(youtube_resolver_test PRIVATE winampsharp_core Qt6::Test)
    add_test(NAME youtube_resolver_test COMMAND youtube_resolver_test)
endif()

install(TARGETS winampsharp RUNTIME DESTINATION bin)
install(FILES packaging/linux/winampsharp.desktop DESTINATION share/applications)
install(FILES resources/icons/winampsharp.svg
    DESTINATION share/icons/hicolor/scalable/apps
    RENAME winampsharp.svg
)
