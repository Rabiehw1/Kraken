# Modified by Kraken contributors on 2026-12-20 for Kraken's name.
# Define GNU standard installation directories
include(GNUInstallDirs)

# Generate git-version.h at build time.
include(${CMAKE_CURRENT_SOURCE_DIR}/git-version.cmake)

# Check for a sufficient compiler and set build options
include(ConfigureCompiler)
include(CheckFunctionExists)

set(CMAKE_CXX_STANDARD 23)

if(UNIX AND NOT APPLE AND NOT ANDROID)
    add_compile_definitions(DATADIR="${CMAKE_INSTALL_FULL_DATADIR}/kraken")
    # Optionally enable X11 for window management
    find_package(X11)
    if(X11_FOUND)
        add_compile_definitions(HAVE_X11)
    endif()
    find_package(Wayland)
    if(WAYLAND_FOUND)
        add_compile_definitions(HAVE_WAYLAND)
    endif()
endif()

if (NOT ANDROID)
    # Qt
    # finds Qt libraries and setups custom commands for MOC and UIC
    # Must be done here because generated MOC and UIC targets cant
    # be found otherwise
    include(${CMAKE_SOURCE_DIR}/3rdparty/qt6.cmake)
endif()

# subdirectories
add_subdirectory(Emu)

if (NOT ANDROID)
    add_subdirectory(krakenqt)
endif()

gen_git_version(${CMAKE_CURRENT_SOURCE_DIR})

if (NOT ANDROID)
    # Build kraken_lib
    add_library(kraken_lib STATIC)

    if(WIN32)
        target_compile_definitions(kraken_lib PRIVATE UNICODE _UNICODE)
    endif()

    set_target_properties(kraken_lib
        PROPERTIES
            AUTOMOC ON
            AUTOUIC ON)

    target_link_libraries(kraken_lib
        PUBLIC
            3rdparty::stblib
            3rdparty::libevdev
            kraken_emu
        PRIVATE
            kraken_ui
            3rdparty::discordRPC
            3rdparty::qt6
            3rdparty::hidapi
            3rdparty::libusb
            3rdparty::wolfssl
            3rdparty::libcurl
            3rdparty::zlib
            3rdparty::fusion)

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        #on some Linux distros shm_unlink and similar functions are in librt only
        target_link_libraries(kraken_lib PRIVATE rt)
    elseif(NOT WIN32 AND NOT CMAKE_CXX_FLAGS MATCHES "LIBICONV_PLUG")
        #it seems like glibc includes the iconv functions we use but other libc
        #implementations like the one on OSX don't seem implement them
        target_link_libraries(kraken_lib PRIVATE iconv)
    endif()

    # Unix display manager
    if(X11_FOUND)
        target_link_libraries(kraken_lib PRIVATE X11::X11 xkbcommon-x11)
    elseif(USE_VULKAN AND UNIX AND NOT WAYLAND_FOUND AND NOT APPLE AND NOT ANDROID)
        # Wayland has been checked in 3rdparty/CMakeLists.txt already.
        message(FATAL_ERROR "Kraken requires either X11 or Wayland (or both) for Vulkan.")
    endif()

    if(WIN32)
        target_link_libraries(kraken_lib PRIVATE ws2_32 Iphlpapi Winmm Psapi gdi32 setupapi)
    else()
        target_link_libraries(kraken_lib PRIVATE ${CMAKE_DL_LIBS})
    endif()

    if(USE_PRECOMPILED_HEADERS)
        target_precompile_headers(kraken_lib PRIVATE stdafx.h)
    endif()

    # Build kraken executable
    add_executable(kraken WIN32 MACOSX_BUNDLE)
    if(WIN32)
        target_sources(kraken PRIVATE kraken.rc)
        target_compile_definitions(kraken PRIVATE UNICODE _UNICODE)

        # Merged into the generated manifest by the MSVC linker (enables the segment heap)
        if(MSVC)
            target_sources(kraken PRIVATE kraken.manifest)
        else()
            # MinGW linkers don't generate or merge manifests, so embed kraken.manifest as a resource
            target_sources(kraken PRIVATE kraken.mingw.rc)
        endif()
    elseif(APPLE)
        target_sources(kraken PRIVATE kraken.icns update_helper.sh)
        set_source_files_properties(update_helper.sh PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_target_properties(kraken
            PROPERTIES
                MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/kraken.plist.in")
    endif()

    target_sources(kraken
        PRIVATE
            main.cpp
    )

    target_link_libraries(kraken
        PRIVATE
            kraken_lib
    )

    if(USE_PRECOMPILED_HEADERS)
        target_precompile_headers(kraken PRIVATE stdafx.h)
    endif()

    # Copy icons to executable directory
    if(APPLE)
        qt_finalize_target(kraken)
        add_custom_command(TARGET kraken POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/kraken.icns $<TARGET_FILE_DIR:kraken>/../Resources/kraken.icns
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/Icons $<TARGET_FILE_DIR:kraken>/../Resources/Icons
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/GuiConfigs $<TARGET_FILE_DIR:kraken>/../Resources/GuiConfigs
            COMMAND "${MACDEPLOYQT_EXECUTABLE}" "${PROJECT_BINARY_DIR}/bin/kraken.app" "$<$<CONFIG:Debug,RelWithDebInfo>:-no-strip>")
    elseif(UNIX)
        add_custom_command(TARGET kraken POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/Icons $<TARGET_FILE_DIR:kraken>/Icons
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/GuiConfigs $<TARGET_FILE_DIR:kraken>/GuiConfigs)
    elseif(WIN32)
        add_custom_command(TARGET kraken POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/Icons $<TARGET_FILE_DIR:kraken>/Icons
            COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/bin/GuiConfigs $<TARGET_FILE_DIR:kraken>/GuiConfigs
            COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:kraken>/data
            COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_SOURCE_DIR}/bin/data/arcadia-startup-v1
                ${CMAKE_SOURCE_DIR}/bin/data/kraken.mp4 $<TARGET_FILE_DIR:kraken>/data
            COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-compiler-runtime --no-opengl-sw --no-patchqt
                --no-system-d3d-compiler --no-system-dxc-compiler --no-quick-import
                --plugindir "$<IF:$<CXX_COMPILER_ID:MSVC>,$<TARGET_FILE_DIR:kraken>/plugins,$<TARGET_FILE_DIR:kraken>/share/qt6/plugins>"
                --translationdir "$<IF:$<CXX_COMPILER_ID:MSVC>,$<TARGET_FILE_DIR:kraken>/translations,$<TARGET_FILE_DIR:kraken>/share/qt6/translations>"
                --verbose 0 "$<TARGET_FILE:kraken>")
    endif()

    # Unix installation
    if(UNIX AND NOT APPLE)
        # Install the binary
        install(TARGETS kraken RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
        # Install the application icon and menu item
        install(FILES kraken.svg
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/scalable/apps)
        install(FILES kraken.png
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/icons/hicolor/48x48/apps)
        install(FILES kraken.desktop
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/applications)
        install(FILES kraken.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/metainfo)
        # Install other files
        install(DIRECTORY ../bin/Icons
            DESTINATION ${CMAKE_INSTALL_DATADIR}/kraken)
        install(DIRECTORY ../bin/GuiConfigs
            DESTINATION ${CMAKE_INSTALL_DATADIR}/kraken)
        install(DIRECTORY ../bin/test
            DESTINATION ${CMAKE_INSTALL_DATADIR}/kraken)
    endif()
endif()

# Unit tests
if(BUILD_KRAKEN_TESTS)
    find_package(GTest REQUIRED)

    message(STATUS "Building unit tests...")

    add_executable(kraken_test)

    target_sources(kraken_test
        PRIVATE
            tests/test.cpp
            tests/test_address_range.cpp
            tests/test_bit_set.cpp
            tests/test_blob_detector.cpp
            tests/test_cctype.cpp
            tests/test_dmux_pamf.cpp
            tests/test_fmt.cpp
            tests/test_iso_open.cpp
            tests/test_iso_extent.cpp
            tests/test_pair.cpp
            tests/test_rsx_cfg.cpp
            tests/test_rsx_fp_asm.cpp
            tests/test_rsx_mm_queue.cpp
            tests/test_simple_array.cpp
            tests/test_spu_analyser.cpp
            tests/test_sys_fs.cpp
            tests/test_tuple.cpp
            tests/test_types_util.cpp
    )

    target_link_libraries(kraken_test
        PRIVATE
            kraken_lib
            kraken_emu
            GTest::gtest
            GTest::gmock
    )

    target_include_directories(kraken_test
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}
            ${CMAKE_CURRENT_SOURCE_DIR}/..
    )

    include(GoogleTest)
    gtest_discover_tests(kraken_test)

    if(RUN_KRAKEN_TESTS)
        add_custom_target(run_tests
            ALL
            COMMAND ${CMAKE_CTEST_COMMAND} -j -VV --output-on-failure
            DEPENDS kraken_test
     )
    endif()
endif()

# Udev rules, per platform
if (BUNDLE_UDEV_RULES)
    if(CMAKE_SYSTEM_NAME MATCHES "Linux")
        install(FILES ../config/udev/udev.rules
            DESTINATION ${CMAKE_INSTALL_LIBDIR}/udev/rules.d/ RENAME 99-kraken.rules)
    elseif(CMAKE_SYSTEM_NAME MATCHES "FreeBSD")
        install(FILES ../config/udev/devd.conf
            DESTINATION ${CMAKE_INSTALL_SYSCONFDIR}/devd/ RENAME kraken.conf)
    endif()
endif()
