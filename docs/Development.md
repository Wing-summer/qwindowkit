<!-- Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware) -->
<!-- SPDX-License-Identifier: Apache-2.0 -->

# Development Notes

**Language:** English | [简体中文](./Development.zh-CN.md)

This document records the project structure of QWindowKit, the detailed conventions, the design rationale of the build system, the test approach, and known issues. The collaboration rules are in [AGENTS.md](../AGENTS.md) at the repository root.

## Project Structure

QWindowKit replaces the system title bar with a title bar drawn by the application, while preserving system behaviors such as window moving, resizing, the system menu, and Snap Layout on Windows. The project provides three libraries: QWKCore, QWKWidgets, and QWKQuick.

| Directory | Contents |
|---|---|
| `src/core` | QWKCore, containing the platform-independent parts and one window context per platform |
| `src/core/shared` | Small components shared across platforms |
| `src/widgets` | QWKWidgets, a thin layer that connects the core agent to `QWidget` |
| `src/quick` | QWKQuick, a thin layer that connects the core agent to `QQuickWindow`, independent of `src/widgets` |
| `cmake` | Build functions, one feature per file |
| `share` | Templates of the integration files for users who do not use CMake, namely the qmake `.pri` and the MSBuild `.props`. `share/install.cmake` generates them at configure time if `QWINDOWKIT_INSTALL` is on and installs them with the package |
| `examples` | Runnable examples, which use their own `qwk_add_example` instead of the build functions of `src/` |
| `tests` | Tests, described in "Tests" |
| `LICENSES` | License texts of the code from which parts of QWindowKit derive |
| `docs` | User manual, to-do list, changelog translations, and this document |

Within the repository, only `tests/buildsystems/` uses the generated integration files.

### Window Contexts

Platform differences are concentrated in the implementations of `AbstractWindowContext`, located in `src/core/contexts/`.

| Platform | Implementation |
|---|---|
| Windows | `win32windowcontext.cpp` |
| macOS | `cocoawindowcontext.mm` |
| Linux X11 | `x11context.cpp` |
| Linux Wayland | `waylandcontext.cpp` |
| Fallback | `qtwindowcontext.cpp`, emulated with Qt only |

## Build System

All functions required by the build are located in `cmake/`. `src/conf.cmake` only sets project constants and finds Qt in directory scope. Configuration requires no external CMake package and no submodule.

The root of the build output is `QWINDOWKIT_BUILD_DIR`. If the variable is undefined, the root `CMakeLists.txt` takes `QWINDOWKIT_BUILD_BASE_DIR`, then `QMSETUP_BUILD_DIR`, and otherwise `<build directory>/out`. The former two variables are accepted for existing parent projects. `src/conf.cmake` derives `QWINDOWKIT_BUILD_RUNTIME_DIR`, `QWINDOWKIT_BUILD_LIBRARY_DIR`, `QWINDOWKIT_BUILD_INCLUDE_DIR`, `QWINDOWKIT_BUILD_DATA_DIR`, and `QWINDOWKIT_BUILD_DOC_DIR` from the root for the library targets, and a value supplied by the parent project or the cache takes precedence. The examples use the `CMAKE_*_OUTPUT_DIRECTORY` of the parent project if defined, and the directories under the root otherwise.

### Organization of CMake Functions

New or replaced CMake functions follow the convention of stdware/stdcorelib. Each file provides one feature and is placed in `cmake/` at the repository root. The file name is in upper camel case and named after the feature, for example `AddWinRC.cmake` and `AddInstallPackageRule.cmake`. The root `CMakeLists.txt` includes each file explicitly with `include()`. `cmake/` is not installed with the package, because consumers do not call the build functions of this repository.

Functions and macros are not defined in `src/CMakeLists.txt` or in the `CMakeLists.txt` of a module. A helper that generates a whole set of functions as a replacement for qmsetup is not written either.

### Generated Files

A generated file must not be rewritten if its content is unchanged, because every translation unit that depends on the file is otherwise recompiled. The implementation reads the existing file, compares the content, and calls `file(WRITE)` only if the content differs. The directory is not deleted and rewritten as a whole. `file(CONFIGURE)` and `configure_file()` write a temporary file before comparing, which took 6.6 s for 2000 files in a measurement. These commands are therefore not used for bulk generation.

### CMake File Header

Each file begins with its copyright and SPDX lines as `#` comments, followed by a `#[[ ... ]]` block that specifies the calling form and the preconditions. The first line starts with a verb and describes the feature. The calling form follows, with optional arguments in square brackets. The remaining text specifies default values, the resolution of relative paths, the cases without effect, and the reasons for these cases. If the file depends on other files in `cmake/`, a final `Requires` line lists each dependency. `cmake/AddWinRC.cmake` serves as the example:

```cmake
# Copyright (C) 2023-present Stdware Collections (https://www.github.com/stdware)
# SPDX-License-Identifier: Apache-2.0

#[[
# Adds Windows version information and an optional icon to an executable or a shared library.
#
# qwk_add_win_rc(<target>
#     [NAME <name>]
#     [VERSION <version>]
#     [DESCRIPTION <description>]
#     [COPYRIGHT <copyright>]
#     [ICON <ico>]
# )
#
# NAME defaults to the target name, VERSION to PROJECT_VERSION, DESCRIPTION to
# PROJECT_DESCRIPTION, and COPYRIGHT to NAME. A relative ICON is resolved against the current
# source directory. The function has no effect on other platforms and on other target types,
# because a static library has no binary of its own to carry the resource.
#
# A changed icon compiles the resource again at the next build without a configure.
#
# Requires cmake/WriteIfDifferent.cmake.
#]]
```

### Argument Parsing

Before `cmake_parse_arguments`, three lines `set(options ...)`, `set(oneValueArgs ...)`, and `set(multiValueArgs ...)` declare the keywords, which are then passed as `"${options}" "${oneValueArgs}" "${multiValueArgs}"`. The rule applies to both functions and macros. The prefix is always `FUNC`. A non-empty `FUNC_UNPARSED_ARGUMENTS` is rejected with `FATAL_ERROR`, and a missing required argument is reported in the same way. The reason is given in the entry about `cmake_parse_arguments` in "Known Issues".

### Options and Assignments

Options are defined in the root `CMakeLists.txt` with the `QWINDOWKIT_` prefix. Default values must preserve the existing behavior of a configuration without any arguments.

A function and a non-obvious assignment carry a comment above them that states their purpose and the reason why the default value is not used. Every explicit assignment in `src/conf.cmake` has a reason in its comment, which must be read before the assignment is removed.

Variable expansions used as arguments are quoted. Paths written to disk at configure time contain no generator expressions. `qwk_configure_target` does not call `find_package`. Checks test the platform instead of the compiler. The reasons are given in "Known Issues".

### Compiler and Linker Flags

`cmake/ConfigureBuildFlags.cmake` applies the warning level, the language conformance flags, link-time optimization, dead code elimination, and the install RPATH to every target of the project, including the examples, the tests, and the targets that Qt creates for the project. The root `CMakeLists.txt` defers the call to the end of the root directory, because a target created after the call receives none of the settings. All settings are private and do not reach the exported targets. The settings are not configurable from outside the project.

| Setting | Targets | Configurations | MSVC and clang-cl | Other compilers |
|---|---|---|---|---|
| Symbol visibility and position-independent code | All compiled targets | All | None | `<LANG>_VISIBILITY_PRESET`, `VISIBILITY_INLINES_HIDDEN`, `POSITION_INDEPENDENT_CODE` |
| Warning level | All compiled targets | All | `/W4` | `-Wall -Wextra -Wpedantic` |
| Warnings as errors | All compiled targets in standalone builds | All | `/WX` | `-Werror` |
| Conformance and source encoding | All compiled targets | All | `/permissive- /utf-8` | None |
| Linker manifest | Executables, shared libraries, module libraries | All | `/manifest:no` | None |
| Link-time optimization | Executables, shared libraries, module libraries | Release, MinSizeRel | `INTERPROCEDURAL_OPTIMIZATION` | `INTERPROCEDURAL_OPTIMIZATION` |
| Dead code elimination | Executables, shared libraries, module libraries | Release, MinSizeRel | `/Gy /Gw /Zc:inline`, `/OPT:REF /OPT:ICF /OPT:LBR` | `-ffunction-sections -fdata-sections`, `-Wl,--gc-sections` |
| Install RPATH | Executables, shared libraries, module libraries on Unix platforms | All | None | `$ORIGIN` or `@loader_path`, relative to the library directory |

- The compile options are restricted to C, C++, Objective-C, and Objective-C++ sources with `$<COMPILE_LANGUAGE:...>`, because CMake passes the compile options of a target to every language of the target, and `qwk_add_win_rc` adds a resource file to the shared libraries and the examples on Windows. A probe with an assembly source confirms that an unrestricted option reaches the assembler and a restricted option does not.
- `/OPT:ICF` merges functions with identical machine code, which then share one address. Code of the project must therefore not distinguish two functions by their addresses if their bodies can compile to identical code.
- Clang receives the same warning set as GCC. `-Weverything` is not used, because it enables warnings that contradict each other, such as `-Wc++98-compat`. `/Wall` of MSVC is not used either, because it enables informational warnings about optimizer decisions and structure padding, such as C4710 and C4820.
- On macOS, the dead code elimination consists of `-Wl,-dead_strip` alone, because the Mach-O linker removes unreferenced symbols without separate sections. A Clang with the GNU command line that targets the MSVC ABI receives `-Wl,/OPT:REF` instead of `-Wl,--gc-sections`, because it links with lld-link.
- Static libraries and object libraries receive no link-time optimization, because an installed archive or object file that contains the intermediate code of the optimizer can only be linked by the same compiler version. The dead code flags are restricted to the same target types.
- `check_ipo_supported` checks at configure time whether the compiler and the linker support link-time optimization. If the check fails, the configuration reports the reason and continues without link-time optimization.
- The flags depend on the command-line syntax instead of the platform, therefore the function tests `MSVC`, which CMake sets for every compiler with the command line of cl, including clang-cl. This is the exception to the rule that checks test the platform.
- The include directories of the imported Qt targets are system directories, and the fallback private header directories of `qwk_configure_target` are added as system directories as well, so that warnings inside the Qt headers are not reported as errors.

The install RPATH locates the libraries in `CMAKE_INSTALL_LIBDIR` relative to the binary, so that an installed tree can be moved. A shared library receives `$ORIGIN` on ELF platforms and `@loader_path` on macOS, because the libraries of the project are installed in one directory. An executable receives the path from `CMAKE_INSTALL_BINDIR` to `CMAKE_INSTALL_LIBDIR`, and an executable in a macOS application bundle the path from `Contents/MacOS`. The install RPATH contains no Qt directory, because the location of Qt on the target machine is unknown at build time. A `CMAKE_INSTALL_RPATH` defined by a parent project or in the cache takes precedence. The build tree keeps the absolute build RPATH of CMake.

The project supports single-configuration and multi-configuration generators, including Ninja Multi-Config. Settings that depend on the configuration use `$<CONFIG>` instead of `CMAKE_BUILD_TYPE`, and the output directories contain no generator expression, so that CMake appends the directory of each configuration. CI builds both configurations of Ninja Multi-Config with MSVC and tests the Release configuration.

The settings are target properties and target options instead of global variables and global flags in the root `CMakeLists.txt`, so that a parent project that adds QWindowKit as a subdirectory keeps its own settings. The root `CMakeLists.txt` sets only the library name conventions and the default build type, because `share/install.cmake` reads `CMAKE_DEBUG_POSTFIX` for the generated qmake and MSBuild files. `/manifest:no` is placed ahead of the link options of the target, where a global linker flag would be, because `qwk_add_win_manifest` adds `/manifest` for the Visual Studio generators and the later option takes precedence.

The visibility presets are set for C, C++, Objective-C, and Objective-C++. On Apple platforms, the root `CMakeLists.txt` enables the OBJCXX language, because the `.mm` sources are Objective-C++. Without the language, CMake compiles the `.mm` sources with the C++ rules, and an `enable_language(OBJCXX)` of a parent project would change their compilation. MSVC exports only symbols marked with `__declspec(dllexport)`. MinGW receives `-fvisibility=hidden` and `-fno-keep-inline-dllexport`, and its linker exports only the marked symbols if at least one symbol is marked. A symbol is exported only through the export macros described in "Export Macros".

### Install Layout

The install layout is a commitment to consumers. Downstream `find_package`, `.pri`, and `.props` depend on the paths in the install tree. After a change to the build system, the install tree must therefore be compared file by file. A successful build alone is not sufficient.

## C++

### General

- The namespace is `QWK`.
- PImpl follows the Qt pattern of `Q_DECLARE_PRIVATE` with `d_ptr`.
- Platform-specific implementations reside in their own files instead of accumulating `#ifdef` blocks in one file. Small components shared across platforms reside in `src/core/shared/`.
- clang-format handles the formatting: 100 columns, 4-space indentation, and indentation inside namespaces. Code is not formatted by hand. clang-format runs only on changed files, and `sed -i` is never applied to a whole directory.
- macOS checks use `Q_OS_MACOS`. Qt 6.12 deprecates `Q_OS_MAC`, and standalone builds treat the deprecation warning as an error. `Q_OS_MACOS` exists since Qt 5.8.
- A global static without constructor arguments is declared with `Q_GLOBAL_STATIC_WITH_ARGS(<type>, <name>, ())`, which is the expansion of `Q_GLOBAL_STATIC(<type>, <name>)` in Qt 5 and Qt 6. `Q_GLOBAL_STATIC(<type>, <name>)` passes no argument for the variadic parameter of the Qt 6 macro, which Apple Clang 21 reports under `-Wpedantic` as `-Wvariadic-macro-arguments-omitted`.
- An identifier used only on some platforms is declared inside the same preprocessor condition as its uses, because `-Wunused` reports the declaration on the other platforms.

### Export Macros

The export macros are defined in the global header of each module. `qwk_add_library` defines the two compile definitions `<prefix>_LIBRARY` and `<prefix>_STATIC` according to `MACRO_PREFIX`.

| Module | Header | Export macro | Compile definitions |
|---|---|---|---|
| QWKCore | `src/core/qwkglobal.h` | `QWK_CORE_EXPORT` | `QWK_CORE_LIBRARY`, `QWK_CORE_STATIC` |
| QWKWidgets | `src/widgets/qwkwidgetsglobal.h` | `QWK_WIDGETS_EXPORT` | `QWK_WIDGETS_LIBRARY`, `QWK_WIDGETS_STATIC` |
| QWKQuick | `src/quick/qwkquickglobal.h` | `QWK_QUICK_EXPORT` | `QWK_QUICK_LIBRARY`, `QWK_QUICK_STATIC` |

### Private Headers

Private classes and private headers end with `_p.h`. Private headers are installed under `include/QWindowKit/<module>/private/`. A change to a private header therefore affects consumers as well.

### Compile-Time Switches

Compile-time switches are declared in `src/CMakeLists.txt` and generated into `QWKCore/qwkconfig.h` with the value 1 or -1. Sources read a switch with `#if QWINDOWKIT_CONFIG(ENABLE_XXX)` and do not bypass the macro with `#ifdef`. `QWINDOWKIT_CONFIG` is defined in `qwkglobal.h` and expands to `((1 / QWINDOWKIT_##feature) == 1)`, which produces an error for an undefined name.

## Naming

| Item | Rule | Example |
|---|---|---|
| Build function | `qwk_` prefix, including utility functions used only by other files in `cmake/` | `qwk_add_win_rc` |
| File-internal build function | `_qwk_` prefix, called only within the defining file | `_qwk_configure_target_include_qt_private` in `cmake/ConfigureTarget.cmake` |
| Option and cache variable | `QWINDOWKIT_` prefix | `QWINDOWKIT_BUILD_QUICK` |
| Preprocessor macro | Prefix by module | `QWK_CORE`, `QWK_WIDGETS`, `QWK_QUICK` |
| Class | Upper camel case, `Private` suffix for private classes | `WidgetWindowAgentPrivate` |
| Member | Lower camel case | `systemButtonAreaWidget` |
| Private header | `_p.h` suffix | `widgetwindowagent_p.h` |
| File in `cmake/` | Upper camel case, named after the feature | `AddWinRC.cmake` |
| Document in `docs/` | Upper camel case with an optional `.<lang>` suffix. `TODO.md`, `README.<lang>.md`, and `AGENTS.<lang>.md` are exceptions | `UserManual.md`, `UserManual.zh-CN.md` |

`<lang>` is a language tag such as `zh-CN`. A document without a language tag is the English version.

The qmsetup prefixes `qm_` and `_qm_` and the helper-internal prefix `_repo_` must not appear in this repository again.

## Comments

- Every declaration of the public interface carries a documentation comment in its public header, directly above the declaration, so that the comment is visible in the installed headers and in the tooltips of an IDE. The public interface consists of the installed headers without the `private/` directory. Doxygen parses the comments and publishes the reference documentation.
- A documentation comment is a `/** ... */` block with the Doxygen commands `@brief`, `@param`, `@return`, `@sa`, `@note`, `@warning`, and `@code` with `@endcode`. A class, an enumeration, every enumerator, every function including signals, every macro, and every property are documented. The `@brief` line of a function begins with a verb, and `@return` states the value for every case. A boolean query states "Returns whether ...". The `.cpp` files contain no documentation comments of the public interface.
- A comment of more than one line is a `/* ... */` block. Every line inside the block begins with ` *`, and the asterisk of each line, including the closing `*/`, is in the column of the asterisk of the opening `/*`. Consecutive `//` lines are not used. A single-line comment uses either `//` or `/* ... */`.
- The following example shows both forms:

```cpp
/**
 * @brief Sets the title bar widget of the window.
 *
 * @param titleBar The title bar, or @c nullptr to remove the title bar.
 * @sa titleBar()
 */
void setTitleBar(QWidget *titleBar);

/*
 * The release arrives as a non-client message, which Qt ignores, therefore the grab is reset
 * explicitly.
 */
resetQtGrabbedControl(host);
```

- An implementation comment explains a complex procedure, a behavior that a reader is likely to misread, and a mechanism that the design depends on. Code that states its purpose by itself carries no comment.
- Every text file in which a comment is possible begins with its copyright lines and the line `SPDX-License-Identifier: Apache-2.0` in the comment syntax of the file. The full license text of QWindowKit appears only in `LICENSE`. `LICENSES/` holds the license texts of the code from which parts of QWindowKit derive, such as `LICENSES/FramelessHelper-MIT.txt`. These files remain verbatim and carry no SPDX header.
- Comments contain no dashes and do not join clauses with semicolons. A sentence is broken instead. Comments use American spelling.
- Content that a few words can express is not written as a paragraph. Comments state constraints, ownership, lifetime, and the reason why the implementation can only be as it is. Comments do not repeat what the signature already states, and do not split one sentence into three.
- Comments are not archaeological. A comment keeps the reason why the current implementation must be as it is, and drops accounts of former implementations and later corrections. Comments that record former implementation errors, and rejected approaches with a clear and important reason, are kept, as described in "Writing Style" of AGENTS.md.
- Long parts of design rationale belong in `docs/`, not in documentation comments.
- Conventions common to the whole project are written in AGENTS.md or in this document and are not explained again at each place of use.

## Tests

`QWINDOWKIT_BUILD_TESTS` enables the tests, which CTest runs.

`tests/buildsystems/` contains consumer build tests. Each test first installs a copy into a prefix directory in the build tree, then builds a small program with CMake, qmake, and MSBuild respectively and links the program against the install tree. The tests verify the paths and library names in the package configuration, the `.pri`, and the `.props`.

### Test Organization

| Directory | Content | Platforms |
|---|---|---|
| `tests/unit/` | Unit and component tests of the production code with substitute contexts and delegates, on the offscreen QPA | All |
| `tests/buildsystems/` | Consumer builds, package components, the Qt major version of the package, and the qmake reconfiguration chain | All, if the tools are found |
| `tests/qmltypes/` | Installed QML module metadata, `qmllint`, and runtime registration of a consumer | All, with Qt 6.3 or later |
| `tests/windows/`, `tests/widgetborder/`, `tests/quickborder/`, `tests/fallbackcursor/` | Native integration tests with real HWNDs and the Windows QPA | Windows |
| `tests/manual/` | Manual acceptance procedures for behavior that requires real Cocoa input | macOS, manual |

The directory of a suite documents its cases, its limits and its commands in `README.md` and in the documents that the README links. These documents are the only description of the suite.

The unit and component tests carry the `fast` label, and the `qwk_fast_unit_tests` target builds only them. Each test runner requires the exact number of passes, including initialization and cleanup, and rejects skips and expected failures, therefore a lost test function or data row fails. The stages of the qmake reconfiguration chain carry the `reconfigure` label, and CI runs them in a separate step. `testpolicy.timeouts` requires an explicit `TIMEOUT` greater than 0 and at most 600 seconds for every registered test.

CI checks that every test expected on the platform of the job has registered before the test step runs. A new test that registers unconditionally on a platform is added to the corresponding list in `.github/workflows/ci.yml`.

### Rules

- Paths, tool locations, and configurations are always passed with `-D` and are never hardcoded in test scripts.
- Each test case uses its own working directory in the build tree, cleared before the run. Test cases share no state.
- If a platform or tool is unavailable, the test is skipped with the reason stated. Platform checks are not hardcoded, and test cases that always fail are not kept.
- Untested content and the reasons are recorded in `docs/TODO.md`.
- An assertion is classified as checking either the current behavior or the design intent.
- After a behavior is tested, the defect is restored to confirm that the test fails, by changing one expectation or passing a wrong path deliberately, then rebuilding, running, and reverting.

### Rationale

| Rule | Rationale |
|---|---|
| Confirm that the build exit code is 0 before confirming that tests pass | If the build fails, ctest runs the program from the previous build and reports a false pass |
| Confirm that the assertions of a new test are executed | An empty test set also reports a pass |
| After testing a behavior, restore the defect and confirm that the test fails | A passing test is not necessarily an effective test, because the test can encode the defect |
| After a bulk change, verify the number of changed occurrences | `grep -o <pattern> \| wc -l` counts occurrences, while `grep -c` counts lines |

## Known Issues

### CMake

- **`cmake_parse_arguments` does not report unknown keywords** and collects them in `UNPARSED_ARGUMENTS`. A misspelled keyword during a build API migration therefore silently drops the corresponding behavior. Checking `UNPARSED_ARGUMENTS` detects only part of these errors: a misspelled keyword after a multi-value keyword becomes a value of that keyword and does not enter `UNPARSED_ARGUMENTS`. In a measurement on 2026-11-04, `QT_LINK` after `SOURCES` in a call to `qwk_add_example` was merged into `SOURCES`, and `target_sources` reported the error as a missing source file `QT_LINK`. In multi-value keywords whose values receive no further check, such as `PREDEFINED`, this kind of error remains undetected.
- **An unquoted variable expansion is split by argument parsing.** If `VAR` in `DESCRIPTION ${VAR}` contains spaces, the value is split into multiple arguments, and a `oneValueArgs` keyword receives only the first word. The description in the Windows resources was once reduced to its first word for this reason and remained unnoticed for a long time.
- **`out/include/QWKCore/` in the build tree holds both the forwarding headers and `qwkconfig.h`.** `qwk_sync_headers` deletes only the forwarding headers written in its previous run and never clears the directory. The former `qm_sync_include(... FORCE)` deleted the whole directory, which deleted `qwkconfig.h` and rewrote it at every configure, causing 6 translation units to recompile after every reconfigure.
- **Paths written to disk at configure time must not contain generator expressions**, because the generated directory names otherwise contain angle brackets. The default `QMSETUP_BUILD_DIR` of qmsetup contained `$<CONFIG>`, which once required reverting a branch. The forwarding headers, the configuration header, and the qmake and MSBuild files under `QWINDOWKIT_BUILD_DIR` are all written at configure time. The root `CMakeLists.txt` therefore rejects a value that contains generator expressions.
- **`qwk_configure_target` is a function and must not call `find_package`.** The Qt 5 private header directory variables exist only in the scope of the `find_package` call that creates the corresponding target. A lookup inside a function loses the variables when the function returns but keeps the target. A second target therefore neither repeats the lookup nor obtains the variables. Qt modules are found in the directory scope of the directory that uses them or of one of its parents: the libraries in `src/conf.cmake`, the examples in `examples/CMakeLists.txt`, and the tests in `tests/buildsystems/CMakeLists.txt`. The imported targets and `QT_VERSION_MAJOR` found in `src/` do not propagate to sibling directories, therefore each of the three locations performs its own lookup. `qwk_configure_target` reports an error for a module in `QT_LINKS` that is not found, and falls back to the private header directories if a Private module is not found.
- **CMake checks must test the platform instead of the compiler.** If clang targets `x86_64-pc-windows-msvc`, both `MSVC` and `MINGW` are false in CMake, and non-Windows options in an `else()` branch are applied incorrectly. Compiler flags are the exception, because they depend on the command-line syntax. `cmake/ConfigureBuildFlags.cmake` therefore tests `MSVC` for the syntax and the platform for the linker.
- **`check_ipo_supported` rejects OBJCXX, and `INTERPROCEDURAL_OPTIMIZATION` does not reach OBJCXX sources.** With OBJCXX in `LANGUAGES`, the check reports `language(s) 'OBJCXX' not supported` and therefore no support for any language. A version of `cmake/ConfigureBuildFlags.cmake` that passed every enabled language disabled link-time optimization in the whole Release build, and all tests still passed. With the property alone, the `.mm` sources were compiled without `-flto`. The function therefore checks C++ alone and adds `CMAKE_OBJCXX_COMPILE_OPTIONS_IPO` to OBJCXX sources explicitly. A change to the function must be checked by counting the `-flto` flags in `compile_commands.json`, because the tests do not detect missing link-time optimization.
- **On Windows, CMake `file(WRITE)` writes CRLF in text mode, and `file(READ)` converts the line endings back to LF.** The read-and-compare of generated files therefore still holds on Windows, and the generated headers are CRLF as well. A comparison of two generated files must apply the same line-ending handling to both sides.

### Windows Toolchain

- **Do not compose `cmd /c "xxx.bat && ..."` in a non-interactive shell.** Git Bash or PowerShell splits the quoted string again, cmd receives an incomplete command, opens an interactive shell, and blocks. Write the commands into a `.bat` file and run the file instead.
- **Do not write Chinese text in `.bat` files.** cmd reads the file in the ANSI code page, which decodes UTF-8 comments into garbled text that is executed as commands.
- **Qt headers require `/Zc:__cplusplus` and `/permissive-`.** The qmake mkspec adds both options automatically. A handwritten vcxproj or other MSBuild project must add them explicitly, otherwise compilation fails inside the Qt headers.

### Text Processing

- **`sed -i` converts CRLF to LF.** Check the line endings with `grep -qU $'\r'` before a change, and use an editing tool for CRLF files.
- **Every `sed` substitution must carry a line address**, otherwise the substitution applies globally, and later expressions match text already changed by earlier ones.
