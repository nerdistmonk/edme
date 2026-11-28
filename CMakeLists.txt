cmake_minimum_required(VERSION 3.18)

project(edme
  VERSION 9.3
  DESCRIPTION "edme, a small and friendly text editor"
  LANGUAGES C)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
  message(FATAL_ERROR "edme is only supported on Linux.")
endif()
if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU")
  message(FATAL_ERROR "edme must be built with GCC (found ${CMAKE_C_COMPILER_ID}).")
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
set(ALTRCNAME "" CACHE STRING "Name of the per-user config file in the home directory (empty = .edmerc)")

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

# Compile the default settings and every syntax file into the binary, as byte arrays.
file(GLOB NANO_SYNTAX_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/syntax/*.nanorc)
file(GLOB NANO_SYNTAX_EXTRA_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/syntax/extra/*.nanorc)
set(NANO_BUILTIN_DEFAULTS ${CMAKE_SOURCE_DIR}/doc/sample.edmerc)
set(NANO_BUILTIN_SYNTAXES ${NANO_SYNTAX_FILES} ${NANO_SYNTAX_EXTRA_FILES})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${NANO_BUILTIN_DEFAULTS} ${NANO_BUILTIN_SYNTAXES})

macro(nano_embed_bytes INDEX SRC)
  file(READ ${SRC} nano_hex HEX)
  if(nano_hex STREQUAL "")
    message(FATAL_ERROR "Cannot embed the empty file ${SRC}")
  endif()
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1, " nano_bytes "${nano_hex}")
  string(APPEND NANO_BUILTIN_C "static unsigned char nano_bytes_${INDEX}[] = {\n${nano_bytes}\n};\n\n")
endmacro()

set(NANO_BUILTIN_C "#include \"builtin.h\"\n\n")
nano_embed_bytes(defaults ${NANO_BUILTIN_DEFAULTS})
string(APPEND NANO_BUILTIN_C "struct builtin_file builtin_defaults = {\n\t\"<builtin>/defaults\", nano_bytes_defaults, sizeof(nano_bytes_defaults)\n};\n\n")

set(NANO_BUILTIN_TABLE "")
set(nano_index 0)
foreach(nano_file IN LISTS NANO_BUILTIN_SYNTAXES)
  file(RELATIVE_PATH nano_rel ${CMAKE_SOURCE_DIR}/syntax ${nano_file})
  nano_embed_bytes(${nano_index} ${nano_file})
  string(APPEND NANO_BUILTIN_TABLE "\t{ \"<builtin>/${nano_rel}\", nano_bytes_${nano_index}, sizeof(nano_bytes_${nano_index}) },\n")
  math(EXPR nano_index "${nano_index} + 1")
endforeach()
string(APPEND NANO_BUILTIN_C "struct builtin_file builtin_syntaxes[] = {\n${NANO_BUILTIN_TABLE}};\n\n")
string(APPEND NANO_BUILTIN_C "const size_t builtin_syntax_count = sizeof(builtin_syntaxes) / sizeof(builtin_syntaxes[0]);\n")
file(CONFIGURE OUTPUT ${NANO_GENERATED_DIR}/builtin_data.c CONTENT "${NANO_BUILTIN_C}")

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

add_executable(edme ${NANO_SOURCES} ${NANO_GENERATED_DIR}/builtin_data.c)
target_compile_definitions(edme PRIVATE HAVE_CONFIG_H)
target_compile_options(edme PRIVATE -Wall)
target_include_directories(edme PRIVATE ${NANO_GENERATED_DIR} ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(edme PRIVATE ${NANO_CURSES_LIB})

install(TARGETS edme RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(CODE "
  file(REMOVE \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}/redme\")
  execute_process(COMMAND \"${CMAKE_COMMAND}\" -E create_symlink edme redme
                  WORKING_DIRECTORY \"\$ENV{DESTDIR}${CMAKE_INSTALL_FULL_BINDIR}\")
")

install(FILES doc/edme.1 doc/redme.1 DESTINATION ${CMAKE_INSTALL_MANDIR}/man1)
install(FILES doc/edmerc.5 DESTINATION ${CMAKE_INSTALL_MANDIR}/man5)

find_program(MAKEINFO_EXECUTABLE NAMES makeinfo)
if(MAKEINFO_EXECUTABLE)
  add_custom_command(
    OUTPUT ${CMAKE_BINARY_DIR}/doc/edme.info
    COMMAND ${MAKEINFO_EXECUTABLE} -o ${CMAKE_BINARY_DIR}/doc/edme.info ${CMAKE_SOURCE_DIR}/doc/edme.texi
    DEPENDS ${CMAKE_SOURCE_DIR}/doc/edme.texi
    COMMENT "Building edme.info")
  add_custom_target(info ALL DEPENDS ${CMAKE_BINARY_DIR}/doc/edme.info)
  install(FILES ${CMAKE_BINARY_DIR}/doc/edme.info DESTINATION ${CMAKE_INSTALL_INFODIR})
else()
  message(STATUS "makeinfo not found: the edme.info manual will not be built")
endif()
