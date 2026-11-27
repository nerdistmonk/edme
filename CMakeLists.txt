cmake_minimum_required(VERSION 3.18)

project(nano
  VERSION 9.3
  DESCRIPTION "GNU nano, a small and friendly text editor"
  LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "nano is only supported on Linux.")
endif()
if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
  message(FATAL_ERROR "nano must be built with GCC (found ${CMAKE_C_COMPILER_ID}).")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(GNUInstallDirs)
include(CheckIncludeFile)
include(CheckFunctionExists)
include(CheckCSourceCompiles)
include(CMakePushCheckState)

option(ENABLE_EXTRA "Include the hidden easter egg" OFF)
option(ENABLE_HISTORIES "Save search and cursor-position history between sessions" OFF)
option(ENABLE_LINTER "Run an external linter on the buffer" OFF)
option(ENABLE_DEBUG "Enable debug messages and abort on failing asserts" OFF)
set(ALTRCNAME "" CACHE STRING "Alternate name for the nanorc file (empty = default name)")

find_library(NANO_NCURSESW_LIBRARY NAMES ncursesw)
find_library(NANO_NCURSES_LIBRARY NAMES ncurses)
find_library(NANO_CURSES_LIBRARY NAMES curses)
if(NANO_NCURSESW_LIBRARY)
  set(NANO_CURSES_LIB ${NANO_NCURSESW_LIBRARY})
elseif(NANO_NCURSES_LIBRARY)
  set(NANO_CURSES_LIB ${NANO_NCURSES_LIBRARY})
elseif(NANO_CURSES_LIBRARY)
  set(NANO_CURSES_LIB ${NANO_CURSES_LIBRARY})
else()
  message(FATAL_ERROR "No curses library found. Install libncurses-dev (Debian/Ubuntu) or ncurses-devel (Fedora).")
endif()

cmake_push_check_state(RESET)
set(CMAKE_REQUIRED_LIBRARIES ${NANO_CURSES_LIB})

check_include_file(ncurses.h HAVE_NCURSES_H)
check_include_file(limits.h HAVE_LIMITS_H)
check_include_file(pwd.h HAVE_PWD_H)
check_include_file(sys/param.h HAVE_SYS_PARAM_H)
check_include_file(termios.h HAVE_TERMIOS_H)
check_include_file(term.h HAVE_TERM_H)

check_function_exists(use_default_colors HAVE_USE_DEFAULT_COLORS)
check_function_exists(set_escdelay HAVE_SET_ESCDELAY)
check_function_exists(key_defined HAVE_KEY_DEFINED)
check_function_exists(define_key HAVE_DEFINE_KEY)

check_function_exists(wget_wch NANO_HAVE_WGET_WCH)
set(ENABLE_UTF8 OFF)
if(NANO_HAVE_WGET_WCH)
  check_function_exists(iswalpha NANO_HAVE_ISWALPHA)
  check_function_exists(iswalnum NANO_HAVE_ISWALNUM)
  check_function_exists(iswpunct NANO_HAVE_ISWPUNCT)
  check_function_exists(mbstowcs NANO_HAVE_MBSTOWCS)
  check_function_exists(wctomb NANO_HAVE_WCTOMB)
  if(NANO_HAVE_ISWALPHA AND NANO_HAVE_ISWALNUM AND NANO_HAVE_ISWPUNCT AND NANO_HAVE_MBSTOWCS AND NANO_HAVE_WCTOMB)
    set(ENABLE_UTF8 ON)
  endif()
endif()

check_c_source_compiles("
#include <curses.h>
int main(void) { int testcolor = COLOR_WHITE; return 0; }
" NANO_CURSES_COLOR_PLAIN)
set(NEED_XOPEN_SOURCE_EXTENDED OFF)
if(NOT NANO_CURSES_COLOR_PLAIN)
  cmake_push_check_state(RESET)
  set(CMAKE_REQUIRED_LIBRARIES ${NANO_CURSES_LIB})
  set(CMAKE_REQUIRED_DEFINITIONS -D_XOPEN_SOURCE_EXTENDED=1)
  check_c_source_compiles("
#include <curses.h>
int main(void) { int testcolor = COLOR_WHITE; return 0; }
" NANO_CURSES_COLOR_XOPEN)
  cmake_pop_check_state()
  if(NANO_CURSES_COLOR_XOPEN)
    set(NEED_XOPEN_SOURCE_EXTENDED ON)
  else()
    message(WARNING "Color test failed with and without _XOPEN_SOURCE_EXTENDED; the build may not compile.")
  endif()
endif()

cmake_pop_check_state()

check_c_source_compiles("
#include <regex.h>
#ifndef REG_ENHANCED
#error REG_ENHANCED is not available
#endif
int main(void) { return 0; }
" NANO_HAVE_REG_ENHANCED)
if(NANO_HAVE_REG_ENHANCED)
  set(NANO_REG_EXTENDED "REG_EXTENDED | REG_ENHANCED")
else()
  set(NANO_REG_EXTENDED "REG_EXTENDED")
endif()

check_function_exists(fchmod HAVE_FCHMOD)
check_function_exists(fchown HAVE_FCHOWN)
check_function_exists(flockfile HAVE_FLOCKFILE)
check_function_exists(funlockfile HAVE_FUNLOCKFILE)
check_function_exists(fork HAVE_FORK)
check_function_exists(fsync HAVE_FSYNC)
check_function_exists(geteuid HAVE_GETEUID)
check_function_exists(pipe HAVE_PIPE)
check_function_exists(wait HAVE_WAIT)
check_function_exists(waitpid HAVE_WAITPID)

set(NANO_SYSCONFDIR ${CMAKE_INSTALL_FULL_SYSCONFDIR})
if(ALTRCNAME)
  set(NANO_RCFILE_DEFINE "#define RCFILE_NAME \"${ALTRCNAME}\"")
else()
  set(NANO_RCFILE_DEFINE "")
endif()
if(ENABLE_DEBUG)
  set(NANO_DEBUG_DEFINE "#define DEBUG 1")
else()
  set(NANO_DEBUG_DEFINE "#define NDEBUG 1")
endif()

set(NANO_GENERATED_DIR ${CMAKE_BINARY_DIR}/generated)
configure_file(config.h.in ${NANO_GENERATED_DIR}/config.h @ONLY)

execute_process(
  COMMAND git describe --tags
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  OUTPUT_VARIABLE NANO_GIT_DESCRIBE
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
  RESULT_VARIABLE NANO_GIT_RESULT)
if(NANO_GIT_RESULT EQUAL 0 AND NANO_GIT_DESCRIBE)
  set(NANO_REVISION_LINE "#define REVISION \"${NANO_GIT_DESCRIBE}\"")
else()
  set(NANO_REVISION_LINE "")
endif()
file(CONFIGURE OUTPUT ${NANO_GENERATED_DIR}/revision.h CONTENT "${NANO_REVISION_LINE}\n")

set(NANO_SOURCES
  src/chars.c
  src/color.c
  src/cut.c
  src/files.c
  src/global.c
  src/help.c
  src/history.c
  src/move.c
  src/nano.c
  src/prompt.c
  src/rcfile.c
  src/search.c
  src/text.c
  src/utils.c
  src/winio.c)

add_executable(nano ${NANO_SOURCES})
target_compile_definitions(nano PRIVATE HAVE_CONFIG_H)
target_compile_options(nano PRIVATE -Wall)
target_include_directories(nano PRIVATE ${NANO_GENERATED_DIR})
target_link_libraries(nano PRIVATE ${NANO_CURSES_LIB})

install(TARGETS nano RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(CODE "
  file(REMOVE \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}/rnano\")
  execute_process(COMMAND \"${CMAKE_COMMAND}\" -E create_symlink nano rnano
                  WORKING_DIRECTORY \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}\")
")

file(GLOB NANO_SYNTAX_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/syntax/*.nanorc)
file(GLOB NANO_SYNTAX_EXTRA_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/syntax/extra/*.nanorc)
install(FILES ${NANO_SYNTAX_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/nano)
install(FILES ${NANO_SYNTAX_EXTRA_FILES} DESTINATION ${CMAKE_INSTALL_DATADIR}/nano/extra)

install(FILES doc/nano.1 doc/rnano.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES doc/nanorc.5 DESTINATION ${CMAKE_INSTALL_MANDIR}/man5)

find_program(MAKEINFO_EXECUTABLE NAMES makeinfo)
if(MAKEINFO_EXECUTABLE)
  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/doc/nano.info
    COMMAND ${MAKEINFO_EXECUTABLE} -o ${CMAKE_BINARY_DIR}/doc/nano.info ${CMAKE_SOURCE_DIR}/doc/nano.texi
    DEPENDS ${CMAKE_SOURCE_DIR}/doc/nano.texi
    COMMENT "Building nano.info")
  add_custom_target(info ALL DEPENDS ${CMAKE_BINARY_DIR}/doc/nano.info)
  install(FILES ${CMAKE_BINARY_DIR}/doc/nano.info DESTINATION ${CMAKE_INSTALL_INFODIR})
else()
  message(STATUS "makeinfo not found: the nano.info manual will not be built")
endif()
