find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(PC_LIBVLC QUIET libvlc)
endif()

set(_LibVLC_ROOT_HINTS
    "${LIBVLC_ROOT}"
    "$ENV{LIBVLC_ROOT}"
)

find_path(LibVLC_INCLUDE_DIR
    NAMES vlc/vlc.h
    HINTS ${_LibVLC_ROOT_HINTS} ${PC_LIBVLC_INCLUDE_DIRS}
    PATH_SUFFIXES sdk/include include
)

find_library(LibVLC_LIBRARY
    NAMES libvlc vlc
    HINTS ${_LibVLC_ROOT_HINTS} ${PC_LIBVLC_LIBRARY_DIRS}
    PATH_SUFFIXES sdk/lib lib lib/x86_64-linux-gnu
)

if(WIN32)
    find_file(LibVLC_RUNTIME_LIBRARY
        NAMES libvlc.dll
        HINTS ${_LibVLC_ROOT_HINTS}
        PATH_SUFFIXES . bin
    )
endif()

set(_LibVLC_REQUIRED_VARS LibVLC_INCLUDE_DIR LibVLC_LIBRARY)
if(WIN32)
    list(APPEND _LibVLC_REQUIRED_VARS LibVLC_RUNTIME_LIBRARY)
endif()

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(LibVLC
    REQUIRED_VARS ${_LibVLC_REQUIRED_VARS}
)

if(LibVLC_FOUND AND NOT TARGET LibVLC::LibVLC)
    if(WIN32)
        add_library(LibVLC::LibVLC SHARED IMPORTED)
        set_target_properties(LibVLC::LibVLC PROPERTIES
            IMPORTED_IMPLIB "${LibVLC_LIBRARY}"
            IMPORTED_LOCATION "${LibVLC_RUNTIME_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${LibVLC_INCLUDE_DIR}"
        )
    else()
        add_library(LibVLC::LibVLC UNKNOWN IMPORTED)
        set_target_properties(LibVLC::LibVLC PROPERTIES
            IMPORTED_LOCATION "${LibVLC_LIBRARY}"
            INTERFACE_INCLUDE_DIRECTORIES "${LibVLC_INCLUDE_DIR}"
        )
    endif()
endif()

mark_as_advanced(LibVLC_INCLUDE_DIR LibVLC_LIBRARY LibVLC_RUNTIME_LIBRARY)
unset(_LibVLC_ROOT_HINTS)
unset(_LibVLC_REQUIRED_VARS)
