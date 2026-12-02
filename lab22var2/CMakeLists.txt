cmake_minimum_required(VERSION 4.5)
project(Copierlab22var2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED)
find_library(URING_LIBRARY NAMES uring REQUIRED)

option(ASM_DUMP "Сохранять подробный ассемблерный вывод (-fverbose-asm -fno-asynchronous-unwind-tables)" OFF)

# Флаги кодогенерации и безопасности GCC (применяются ко всем целям, включая BMI модуля std).
set(GCC_CODEGEN_FLAGS
    -fstrict-flex-arrays=3
    -ftrivial-auto-var-init=zero
    -fzero-init-padding-bits=all
    -funsigned-char
    -fno-delete-null-pointer-checks
    -fno-finite-loops
    -fno-strict-aliasing
)

# Флаги предупреждений GCC для C++23 (применяются ко всем исходникам и модулям проекта).
set(GCC_WARNING_FLAGS
    -Wall
    -Wextra
    -Wpedantic
    -Wshadow
    -Wno-unused-parameter
    -Wpointer-arith
    -Wformat=2
    -Wnull-dereference
    -Wswitch-enum
    -Wswitch-default
    -Wtrivial-auto-var-init
    -Wuseless-cast
    -Wstrict-flex-arrays
    -Wattribute-alias=2
    -Wduplicated-branches
    -Wduplicated-cond
    -Wtrampolines
    -Wundef
    -Wcast-qual
    -Wwrite-strings
    -Wconversion
    -Wsign-conversion
    -Wflex-array-member-not-at-end
    -Wlogical-op
    -Winvalid-pch
    -Wvla-larger-than=1024
    -Wno-error
)

set(GCC_ASM_DUMP_FLAGS
    -fverbose-asm
    -fno-asynchronous-unwind-tables
)

set(COPIER_MODULE_INTERFACES
    modules/Domain.cppm
    modules/Logging.cppm
    modules/Scanner.cppm
    modules/Engine.cppm
    modules/Verifier.cppm
    modules/Report.cppm
    modules/Cli.cppm
    modules/App.cppm
    modules/CopierAll.cppm
)

set(COPIER_MODULE_IMPLS
    src/Domain.cpp
    src/Logging.cpp
    src/Scanner.cpp
    src/SyncCopier.cpp
    src/AsyncCopier.cpp
    src/Verifier.cpp
    src/Report.cpp
    src/Cli.cpp
    src/App.cpp
)

add_library(copier_core STATIC)
target_sources(copier_core
    PUBLIC
        FILE_SET CXX_MODULES
        FILES
            ${COPIER_MODULE_INTERFACES}
    PRIVATE
        ${COPIER_MODULE_IMPLS}
)

# Включаем платформенный Linux io_uring в Boost.Asio строго для модуля реализации AsyncCopier.
set_source_files_properties(
    src/AsyncCopier.cpp
    PROPERTIES
        COMPILE_DEFINITIONS "BOOST_ASIO_HAS_IO_URING=1;BOOST_ASIO_DISABLE_EPOLL=1"
)

target_link_libraries(copier_core
    PUBLIC
        Threads::Threads
    PRIVATE
        Boost::headers
        ${URING_LIBRARY}
)

set(TEST_MODULE_INTERFACES
    tests/TestSuite.cppm
)

set(APP_AND_TEST_SOURCES
    src/main.cpp
    tests/TestSuite.cpp
)

add_executable(lab22var2)
target_sources(lab22var2
    PRIVATE
        FILE_SET CXX_MODULES
        FILES
            ${TEST_MODULE_INTERFACES}
    PRIVATE
        ${APP_AND_TEST_SOURCES}
)

target_link_libraries(lab22var2
    PRIVATE
        copier_core
)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(copier_core PRIVATE ${GCC_CODEGEN_FLAGS})
    target_compile_options(lab22var2 PRIVATE ${GCC_CODEGEN_FLAGS})

    set(ALL_PROJECT_SOURCES
        ${COPIER_MODULE_INTERFACES}
        ${COPIER_MODULE_IMPLS}
        ${TEST_MODULE_INTERFACES}
        ${APP_AND_TEST_SOURCES}
    )
    set_source_files_properties(
        ${ALL_PROJECT_SOURCES}
        PROPERTIES
            COMPILE_OPTIONS "${GCC_WARNING_FLAGS}"
    )

    if (ASM_DUMP)
        set_source_files_properties(
            ${ALL_PROJECT_SOURCES}
            PROPERTIES
                COMPILE_OPTIONS "${GCC_WARNING_FLAGS};${GCC_ASM_DUMP_FLAGS}"
        )
        target_link_options(lab22var2 PRIVATE ${GCC_ASM_DUMP_FLAGS})
    endif()
endif()

enable_testing()
add_test(NAME AllCopierTests COMMAND lab22var2 --test)
