cmake_minimum_required(VERSION 3.16)

project(decade VERSION 0.0.0)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Dependencies -------------------------------------------------------------

find_package(ZLIB REQUIRED)
find_package(PNG REQUIRED)
find_package(Fontconfig REQUIRED)
find_package(Freetype REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(Microsoft.GSL CONFIG REQUIRED)

find_package(Qt6 CONFIG REQUIRED COMPONENTS Widgets OpenGLWidgets PrintSupport Test)

find_package(PkgConfig REQUIRED)
pkg_check_modules(EPOXY REQUIRED epoxy)
pkg_check_modules(ICU REQUIRED icu-uc icu-i18n)

# --- Submodules ----------------------------------------------

add_subdirectory(external/graphics-engine)

# --- Link time optimisation ----------------------------------------------------

# Stands before the targets, because they take the setting over when created.
# A sanitizer build goes without: it merges the units, and the check of the
# initialisation order needs them apart.
include(CheckIPOSupported)
check_ipo_supported(RESULT decade_ipo_supported)
if(decade_ipo_supported AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize")
	set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
	set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELWITHDEBINFO ON)
endif()

# --- Library ------------------------------------------------------------------

# Everything but the entry point, compiled once for the program and the tests.
file(GLOB_RECURSE decade_headers CONFIGURE_DEPENDS src/*.hpp)
file(GLOB_RECURSE decade_sources CONFIGURE_DEPENDS src/*.cpp)
list(REMOVE_ITEM decade_sources ${CMAKE_CURRENT_SOURCE_DIR}/src/application/main.cpp)

add_library(decade_components STATIC ${decade_sources} ${decade_headers})

target_compile_features(decade_components PUBLIC cxx_std_26)
set_target_properties(decade_components PROPERTIES CXX_EXTENSIONS OFF)
set_target_properties(decade_components PROPERTIES AUTOMOC ON)

target_include_directories(decade_components PUBLIC src)

# SYSTEM keeps foreign warnings and clang-tidy findings out of the -Werror gate.
target_include_directories(decade_components SYSTEM PUBLIC
	${EPOXY_INCLUDE_DIRS}
	${ICU_INCLUDE_DIRS}
	external/csv2/include
)

target_link_libraries(decade_components PUBLIC
	Qt6::Widgets
	Qt6::OpenGLWidgets
	Qt6::PrintSupport
	Qt6::Test
	ZLIB::ZLIB
	PNG::PNG
	Fontconfig::Fontconfig
	Freetype::Freetype
	glm::glm
	Microsoft.GSL::GSL
	graphics_engine
	${EPOXY_LIBRARIES}
	${ICU_LIBRARIES}
)

target_compile_definitions(decade_components PUBLIC GLM_ENABLE_EXPERIMENTAL)

# --- Executable ---------------------------------------------------------------

add_executable(decade src/application/main.cpp)
set_target_properties(decade PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(decade PRIVATE decade_components)

# --- Compiler -----------------------------------------------------------

include(CMakePrintHelpers)
cmake_print_variables(
	CMAKE_CXX_COMPILER_ID
	CMAKE_CXX_COMPILER_VERSION
)

set(decade_warnings
	-Wall
	-Wextra
	-Wpedantic
	-Wshadow
	-Wnon-virtual-dtor
	-Woverloaded-virtual
	-Wold-style-cast
	-Wcast-align
	-Wnull-dereference
	-Wdouble-promotion
	-Wformat=2
	-Wmisleading-indentation
	-Wimplicit-fallthrough
	-Wconversion
	-Wsign-conversion
	-Wzero-as-null-pointer-constant
	-Wundef
	-Wfloat-conversion
	-Werror
)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	list(APPEND decade_warnings
		-Wlogical-op
		-Wduplicated-cond
		-Wduplicated-branches
		-Wuseless-cast
	)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
	list(APPEND decade_warnings
		-Wunreachable-code
		-Wextra-semi
	)

	# Clang grades #embed as an extension, and a header the tests include carries it.
	target_compile_options(decade_components PUBLIC -Wno-c23-extensions)
endif()

target_compile_options(decade_components PRIVATE ${decade_warnings})
target_compile_options(decade PRIVATE ${decade_warnings})

option(DECADE_BUILD_TESTS "Build the unit tests (tests/ mirrors src/)" ON)
if(DECADE_BUILD_TESTS)
	enable_testing()
	add_subdirectory(tests)
endif()

# --- Install ------------------------------------------------------------------

# The licence texts travel with the binary: LGPLv3 §4 asks for them beside Qt.
include(GNUInstallDirs)
install(TARGETS decade RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY licenses DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/decade)

# --- Gates --------------------------------------------------------------------

add_custom_target(sanitize-address
	COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR}/san-address -G ${CMAKE_GENERATOR}
		-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
		-DCMAKE_BUILD_TYPE=RelWithDebInfo
		"-DCMAKE_CXX_FLAGS=-D_GLIBCXX_ASSERTIONS -fsanitize=address,leak,undefined,float-cast-overflow,float-divide-by-zero -fno-sanitize-recover=all -fno-omit-frame-pointer"
	COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}/san-address
	COMMAND ${CMAKE_COMMAND} -E env UBSAN_OPTIONS=print_stacktrace=1
		ASAN_OPTIONS=strict_string_checks=1:detect_stack_use_after_return=1:check_initialization_order=1:strict_init_order=1
		${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR}/san-address -j --output-on-failure
	COMMENT "Sanitizer gate: address, leak, undefined, float checks, container assertions"
	VERBATIM USES_TERMINAL)

# -O1, because Memcheck reports uninitialised values that are none at -O2. Qt
# goes without two shortcuts that read past their data on purpose, the
# JIT of its regular expressions and the AES hash. The program tests start decade
# as a process of its own, which Valgrind does not follow.
find_program(DECADE_VALGRIND valgrind)
if(DECADE_VALGRIND)
	cmake_host_system_information(RESULT decade_cores QUERY NUMBER_OF_LOGICAL_CORES)
	add_custom_target(valgrind
		COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR}/valgrind -G ${CMAKE_GENERATOR}
			-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
			-DCMAKE_BUILD_TYPE=
			"-DCMAKE_CXX_FLAGS=-O1 -g -fno-omit-frame-pointer"
			"-DCMAKE_TEST_LAUNCHER=${DECADE_VALGRIND}$<SEMICOLON>--quiet$<SEMICOLON>--error-exitcode=1$<SEMICOLON>--track-origins=yes$<SEMICOLON>--num-callers=30"
			-DDECADE_TEST_SHARDS=${decade_cores}
		COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}/valgrind
		COMMAND ${CMAKE_COMMAND} -E env QT_ENABLE_REGEXP_JIT=0 QT_NO_CPU_FEATURE=aes GTEST_FILTER=-Program*
			${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR}/valgrind -j --output-on-failure
		COMMENT "Valgrind: uninitialised and invalid memory accesses"
		VERBATIM USES_TERMINAL)
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang")

	# The driver has to match the compiler that configured this directory.
	# A distribution carries several LLVM majors side by side, and the
	# unversioned name points at whichever one it calls default — on Ubuntu
	# 26.04 that is 21. The gate then reports findings nobody can reproduce:
	# clang-tidy 21 asks for a `const` pointee on a pointer the function
	# returns non-const, which does not compile (measured 2026-08-10 on
	# `SceneTreePanel::FindItemAt`).
	string(REGEX MATCH "^[0-9]+" DECADE_CLANG_MAJOR ${CMAKE_CXX_COMPILER_VERSION})
	find_program(DECADE_RUN_CLANG_TIDY
		NAMES run-clang-tidy-${DECADE_CLANG_MAJOR} run-clang-tidy
		REQUIRED)

	add_custom_target(clang-tidy
		COMMAND ${DECADE_RUN_CLANG_TIDY} -p ${CMAKE_BINARY_DIR}
			-warnings-as-errors=*
			${CMAKE_CURRENT_SOURCE_DIR}/src/
		WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
		COMMENT "clang-tidy gate"
		VERBATIM USES_TERMINAL)

	add_custom_target(sanitize-memory
		COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${CMAKE_BINARY_DIR}/san-memory -G ${CMAKE_GENERATOR}
			-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
			-DCMAKE_BUILD_TYPE=RelWithDebInfo
			"-DCMAKE_CXX_FLAGS=-fsanitize=memory -fno-omit-frame-pointer"
		COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR}/san-memory
		COMMAND ${CMAKE_CTEST_COMMAND} --test-dir ${CMAKE_BINARY_DIR}/san-memory -j --output-on-failure
		COMMENT "Sanitizer gate -fsanitize=memory"
		VERBATIM USES_TERMINAL)
endif()
