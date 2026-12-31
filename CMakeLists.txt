cmake_minimum_required(VERSION 3.12)

project(cyberiadaml VERSION 1.3.0 LANGUAGES C)

find_package(LibXml2 2.9 REQUIRED)
if(NOT LibXml2_FOUND)
	message(FATAL_ERROR "Cannot find libxml2 library")
endif()

find_package(HTGeom REQUIRED)
if(NOT HTGeom_FOUND)
  message(FATAL_ERROR "Cannot find libhtgeom library")
endif()

if(WIN32 AND NOT CMAKE_CROSSCOMPILING)
  # htgeom is linked through its import library, which does not tell where the
  # DLL is, so the tests cannot get it from $<TARGET_RUNTIME_DLLS>. Under a
  # cross-build the tests run via the emulator with the prefix on its DLL path
  # (WINEPATH), so no copy is needed
  get_filename_component(HTGeom_LIBRARY_DIR "${HTGeom_LIBRARY}" DIRECTORY)
  find_file(HTGeom_RUNTIME_LIBRARY NAMES htgeom.dll
            HINTS "${HTGeom_LIBRARY_DIR}" "${HTGeom_LIBRARY_DIR}/.." "${HTGeom_DIR}"
            PATH_SUFFIXES bin lib)
  if(NOT HTGeom_RUNTIME_LIBRARY)
    message(WARNING "Cannot find htgeom.dll; copy it next to the executables manually")
  endif()
endif()

add_compile_definitions($<$<CONFIG:Debug>:__DEBUG__>)

if(MSVC)
  add_compile_options(/W4)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-Wall)
  add_compile_options(-Wextra)
  add_compile_options(-Wpedantic)
  if(WIN32)
    # MinGW's -Wformat uses the ms_printf archetype and rejects %zu even with
    # __USE_MINGW_ANSI_STDIO (which selects the C99 printf at runtime); the
    # warning is spurious there, so drop the format checks on this target
    # (-Wformat-security would then only warn as "ignored without -Wformat")
    add_compile_options(-Wno-format)
  else()
    add_compile_options(-Wformat-security)
  endif()
endif()

if(WIN32)
  set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
  # use MinGW's C99-conformant printf so %zu works (msvcrt's does not support it)
  add_compile_definitions(__USE_MINGW_ANSI_STDIO=1)
endif()

add_library(cyberiadaml SHARED
			cyb_actions.c
			cyb_arch.c
			cyb_constraints.c
			cyb_error.h
			cyb_regex.h
			cyb_fa.c
			cyb_file.c
			cyb_file.h
			cyb_graph.c
			cyb_graph_recon.c	
			cyb_node_stack.c
			cyb_meta.c
			cyb_regexps.c
			cyb_string.c
			cyb_structs.c
			cyb_text.c
	 		cyb_types.c
			diff.c
			geometry.c
			isomorph.c
			utf8enc.c
			cyberiadaml.c
			cyberiadaml_iso.h
			cyberiadaml_diff.h
)

# the public header includes <cyberiada/htgeom.h>, so the parent of the
# directory holding htgeom.h is needed, not the directory itself
get_filename_component(HTGeom_INCLUDE_ROOT "${HTGeom_INCLUDE_DIR}" DIRECTORY)

# the htgeom include dirs come from the find-module as absolute build-prefix
# paths, so they are build-only: baking them into the export makes the installed
# config non-relocatable (its .deb installs to /usr). The installed htgeom and
# cyberiadaml headers share include/cyberiada, already covered by INSTALL_INTERFACE
target_include_directories(cyberiadaml PUBLIC
				       $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
			               $<INSTALL_INTERFACE:include>
			               $<INSTALL_INTERFACE:include/cyberiada>
				       $<BUILD_INTERFACE:${HTGeom_INCLUDE_DIR}>
				       $<BUILD_INTERFACE:${HTGeom_INCLUDE_ROOT}>)
# libxml2 is internal: the public headers do not include it, so it stays out of
# the export (a consumer of the installed package needs no libxml2-dev)
target_include_directories(cyberiadaml PRIVATE "${LIBXML2_INCLUDE_DIR}")
# the found library paths are linked directly: the *_LIBRARY variables are
# files, not directories. The libxml2 list is expanded unquoted: on Windows it
# carries the optimized/debug keywords, which are read as such only when they
# arrive as separate arguments
# htgeom is linked by its absolute build-prefix path (build-only, so it is not
# baked into the export); at runtime libcyberiadaml.so pulls libhtgeom.so via its
# NEEDED entry, resolved from the install location (/usr/lib)
target_link_libraries(cyberiadaml
				  PRIVATE ${LIBXML2_LIBRARIES}
				  PUBLIC $<BUILD_INTERFACE:${HTGeom_LIBRARY}>)

# the POSIX regexps are not available outside Linux: use the PCRE2 wrapper
if(NOT CMAKE_SYSTEM_NAME STREQUAL Linux)
  find_path(PCRE2_POSIX_INCLUDE_DIR pcre2posix.h)
  find_library(PCRE2_POSIX_LIBRARY NAMES pcre2-posix pcre2-posix-static)
  if(NOT PCRE2_POSIX_INCLUDE_DIR OR NOT PCRE2_POSIX_LIBRARY)
    message(FATAL_ERROR "Cannot find the PCRE2 POSIX wrapper library")
  endif()
  target_include_directories(cyberiadaml PRIVATE "${PCRE2_POSIX_INCLUDE_DIR}")
  target_link_libraries(cyberiadaml PUBLIC "${PCRE2_POSIX_LIBRARY}")
endif()

target_compile_definitions(cyberiadaml PRIVATE
					   $<$<NOT:$<PLATFORM_ID:Linux>>:CYBERIADA_PCRE2_REGEXPS>)

add_subdirectory(parser)

set(MEMORYCHECK_COMMAND_OPTIONS "--tool=memcheck --leak-check=full --error-exitcode=1")
include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

install(TARGETS cyberiadaml EXPORT cyberiadaml
        RUNTIME DESTINATION bin COMPONENT runtime
        LIBRARY DESTINATION lib COMPONENT runtime
        ARCHIVE DESTINATION lib COMPONENT dev)
install(FILES cyberiadaml.h cyberiadaml_iso.h cyberiadaml_diff.h
        DESTINATION include/cyberiada
        COMPONENT dev)
install(EXPORT cyberiadaml DESTINATION lib/cmake/cyberiadaml
        COMPONENT dev)

configure_file(
   ${PROJECT_SOURCE_DIR}/cyberiadaml-config.cmake.in
   ${PROJECT_BINARY_DIR}/cyberiadaml-config.cmake @ONLY)

install(FILES ${PROJECT_BINARY_DIR}/cyberiadaml-config.cmake
	DESTINATION lib/cmake/cyberiadaml
	COMPONENT dev)

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/docs/API.md
	      ${CMAKE_CURRENT_SOURCE_DIR}/docs/ARCHITECTURE.md
	      ${CMAKE_CURRENT_SOURCE_DIR}/docs/BUILD-WINDOWS.md
	DESTINATION share/doc/libcyberiadaml
	COMPONENT dev)
# user-facing docs travel with the runtime package (and the packaged archives)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/ChangeLog.md
	      ${CMAKE_CURRENT_SOURCE_DIR}/README.md
	      ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
	DESTINATION share/doc/libcyberiadaml
	COMPONENT runtime)

# the machine-readable (DEP-5) copyright, where the Debian policy wants it
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/debian-copyright
	DESTINATION share/doc/libcyberiadaml RENAME copyright COMPONENT runtime)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/debian-copyright
	DESTINATION share/doc/libcyberiadaml-dev RENAME copyright COMPONENT dev)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/debian-copyright
	DESTINATION share/doc/libcyberiadaml-parser RENAME copyright COMPONENT parser)

# optional per-release suffix (e.g. ubuntu2604) for the package version, set when
# this lib is rebuilt for a release whose libxml2 soname differs from the shared set
set(DISTRO_TAG "" CACHE STRING "distribution suffix appended to the package version")
configure_file ("${PROJECT_SOURCE_DIR}/CyberiadaMLPackOptions.cmake.in"
                "${PROJECT_BINARY_DIR}/CyberiadaMLPackOptions.cmake"
                @ONLY)
set (CPACK_PROJECT_CONFIG_FILE
     "${PROJECT_BINARY_DIR}/CyberiadaMLPackOptions.cmake")

include(CPack)
