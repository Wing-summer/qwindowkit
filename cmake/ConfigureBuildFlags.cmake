# Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
# SPDX-License-Identifier: Apache-2.0

#[[
# Applies the compiler, linker and install RPATH settings of the project to every target defined in
# a directory and its subdirectories.
#
# qwk_configure_build_flags(<dir>)
#
# Every executable, library and object library is compiled as position-independent code with hidden
# symbols and hidden inline functions, for C, C++, Objective-C and Objective-C++ alike. Symbols are
# exported only through the export macros.
#
# Every executable, library and object library receives the highest regular warning level of its
# compiler. MSVC and clang-cl receive /W4 together with /permissive- and /utf-8. The other
# compilers receive -Wall -Wextra -Wpedantic. Only standalone builds add /WX or -Werror.
# Clang -Weverything includes contradictory warnings, such as -Wc++98-compat. The compile
# options apply to C, C++, Objective-C and Objective-C++ sources only, because CMake passes the
# compile options of a target to every language of the target, including the resource compiler.
#
# Executables, shared libraries and module libraries linked with the command line of MSVC receive
# /manifest:no, ahead of their own link options, so that a manifest that qwk_add_win_manifest adds
# later on the command line takes precedence. They receive link-time optimization if the compiler
# supports it, and dead code elimination, both only in the Release and MinSizeRel configurations.
# Static libraries and object libraries receive neither, because an installed archive or object
# file that contains the intermediate code of the optimizer can only be linked by the same compiler
# version.
#
# On Unix platforms, executables, shared libraries and module libraries receive an install RPATH
# relative to their own location, which finds the libraries in CMAKE_INSTALL_LIBDIR: $ORIGIN on
# ELF platforms and @loader_path on macOS. An executable in a macOS application bundle resolves the
# path from Contents/MacOS. A CMAKE_INSTALL_RPATH defined by the caller or in the cache takes
# precedence, and the targets then keep the value that CMake initializes from it.
#
# All settings are private and do not reach the consumers of exported targets. The flags depend on
# the command line syntax, therefore the checks test MSVC, which CMake sets for every compiler with
# the command line of MSVC, instead of the compiler identification.
#
# Targets created after the call receive none of the settings, therefore the call is deferred to
# the end of the top directory of the project.
#]]
function(qwk_configure_build_flags _dir)
    _qwk_configure_build_flags_collect("${_dir}" _targets)

    if(MSVC)
        set(_compile_flags /W4 /permissive- /utf-8)
        set(_warnings_as_errors /WX)
    else()
        set(_compile_flags -Wall -Wextra -Wpedantic)
        set(_warnings_as_errors -Werror)
    endif()

    if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
        list(APPEND _compile_flags ${_warnings_as_errors})
    endif()

    # Mach-O linkers remove unreferenced symbols without separate sections. A Clang with the GNU
    # command line that targets the MSVC ABI links with lld-link, which accepts the options of
    # link.exe.
    set(_dce_compile_flags)
    set(_dce_link_flags)

    if(MSVC)
        set(_dce_compile_flags /Gy /Gw /Zc:inline)
        set(_dce_link_flags /OPT:REF /OPT:ICF /OPT:LBR)
    elseif(APPLE)
        set(_dce_link_flags -Wl,-dead_strip)
    elseif(WIN32 AND NOT MINGW)
        set(_dce_compile_flags -ffunction-sections -fdata-sections)
        set(_dce_link_flags -Wl,/OPT:REF)
    else()
        set(_dce_compile_flags -ffunction-sections -fdata-sections)
        set(_dce_link_flags -Wl,--gc-sections)
    endif()

    # The sources of the project are C++ and Objective-C++, which uses the compiler of C++. The check
    # covers C++ alone, because check_ipo_supported rejects OBJCXX and then reports no support at
    # all.
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_output LANGUAGES CXX)

    if(NOT _ipo_supported)
        message(STATUS "QWindowKit: link-time optimization is not supported: ${_ipo_output}")
    endif()

    set(_optimized_configs "$<CONFIG:Release,MinSizeRel>")

    # INTERPROCEDURAL_OPTIMIZATION does not add the compile flags to Objective-C and Objective-C++
    # sources, therefore the flags that CMake defines for these languages are added explicitly.
    set(_objc_ipo_flags)

    if(_ipo_supported)
        foreach(_language IN ITEMS OBJC OBJCXX)
            if(CMAKE_${_language}_COMPILE_OPTIONS_IPO)
                set(_flags "${CMAKE_${_language}_COMPILE_OPTIONS_IPO}")
                set(_condition "$<AND:${_optimized_configs},$<COMPILE_LANGUAGE:${_language}>>")
                list(APPEND _objc_ipo_flags "$<${_condition}:${_flags}>")
            endif()
        endforeach()
    endif()

    set(_rpath_origin)

    if(UNIX AND NOT DEFINED CMAKE_INSTALL_RPATH)
        include(GNUInstallDirs)

        if(APPLE)
            set(_rpath_origin "@loader_path")
        else()
            set(_rpath_origin "\$ORIGIN")
        endif()

        file(RELATIVE_PATH _bin_to_lib "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_LIBDIR}")
    endif()

    set(_languages "$<COMPILE_LANGUAGE:C,CXX,OBJC,OBJCXX>")
    set(_linked_types EXECUTABLE SHARED_LIBRARY MODULE_LIBRARY)
    set(_compiled_types ${_linked_types} STATIC_LIBRARY OBJECT_LIBRARY)

    foreach(_target IN LISTS _targets)
        get_target_property(_type ${_target} TYPE)

        if(NOT _type IN_LIST _compiled_types)
            continue()
        endif()

        set_target_properties(${_target} PROPERTIES
            POSITION_INDEPENDENT_CODE ON
            C_VISIBILITY_PRESET hidden
            CXX_VISIBILITY_PRESET hidden
            OBJC_VISIBILITY_PRESET hidden
            OBJCXX_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN ON
        )

        target_compile_options(${_target} PRIVATE "$<${_languages}:${_compile_flags}>")

        if(NOT _type IN_LIST _linked_types)
            continue()
        endif()

        if(MSVC)
            target_link_options(${_target} BEFORE PRIVATE /manifest:no)
        endif()

        if(_ipo_supported)
            set_target_properties(${_target} PROPERTIES
                INTERPROCEDURAL_OPTIMIZATION_RELEASE ON
                INTERPROCEDURAL_OPTIMIZATION_MINSIZEREL ON
            )
            target_compile_options(${_target} PRIVATE ${_objc_ipo_flags})
        endif()

        if(_dce_compile_flags)
            target_compile_options(${_target} PRIVATE
                "$<$<AND:${_optimized_configs},${_languages}>:${_dce_compile_flags}>"
            )
        endif()

        target_link_options(${_target} PRIVATE "$<${_optimized_configs}:${_dce_link_flags}>")

        if(_rpath_origin)
            _qwk_configure_build_flags_rpath(${_target} ${_type} "${_rpath_origin}"
                "${_bin_to_lib}")
        endif()
    endforeach()
endfunction()

# Sets _out to the targets defined in _dir and in all of its subdirectories.
function(_qwk_configure_build_flags_collect _dir _out)
    get_property(_targets DIRECTORY "${_dir}" PROPERTY BUILDSYSTEM_TARGETS)
    get_property(_subdirs DIRECTORY "${_dir}" PROPERTY SUBDIRECTORIES)

    foreach(_subdir IN LISTS _subdirs)
        _qwk_configure_build_flags_collect("${_subdir}" _sub_targets)
        list(APPEND _targets ${_sub_targets})
    endforeach()

    set(${_out} ${_targets} PARENT_SCOPE)
endfunction()

# Sets the install RPATH of _target. _origin is the token for the directory of the binary, and
# _bin_to_lib is the path from the executable directory to the library directory.
function(_qwk_configure_build_flags_rpath _target _type _origin _bin_to_lib)
    if(NOT _type STREQUAL "EXECUTABLE")
        set_target_properties(${_target} PROPERTIES INSTALL_RPATH "${_origin}")
        return()
    endif()

    set(_path "${_bin_to_lib}")

    if(APPLE)
        get_target_property(_bundle ${_target} MACOSX_BUNDLE)

        # The binary of a bundle is <bundle>.app/Contents/MacOS/<name> in the executable directory.
        if(_bundle)
            set(_path "../../../${_path}")
        endif()
    endif()

    string(REGEX REPLACE "/$" "" _path "${_path}")

    if(_path)
        set(_path "${_origin}/${_path}")
    else()
        set(_path "${_origin}")
    endif()

    set_target_properties(${_target} PROPERTIES INSTALL_RPATH "${_path}")
endfunction()
