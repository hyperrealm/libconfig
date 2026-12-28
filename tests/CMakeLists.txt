if(CMAKE_HOST_WIN32)
    set(libname "libconfig")
else()
    set(libname "config")
endif()

add_executable(libconfig_tests
    tests.c
)

target_link_libraries(libconfig_tests
    ${libname}
    libtinytest
)

add_test(
    NAME libconfig_tests
    COMMAND libconfig_tests
    WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/tests
)

if(BUILD_CXX)
    add_executable(libconfig_cxx_tests
        tests_cxx.cpp
    )

    target_link_libraries(libconfig_cxx_tests
        ${libname}++
    )

    add_test(
        NAME libconfig_cxx_tests
        COMMAND libconfig_cxx_tests
        WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}/tests
    )
endif()
