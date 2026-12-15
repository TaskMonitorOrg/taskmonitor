include(GNUInstallDirs)

# GTest
find_package(GTest REQUIRED)
include_directories(${GTEST_INCLUDE_DIRS})
include_directories(${CMAKE_SOURCE_DIR}/tests/dummy)
include_directories(${CMAKE_SOURCE_DIR}/source)

configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/taskmonitor.conf
    ${CMAKE_BINARY_DIR}/tests/assets/taskmonitor.conf)

configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/taskmonitor_var0.conf
    ${CMAKE_BINARY_DIR}/tests/assets/taskmonitor_var0.conf)

configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/taskmonitor_var1.conf
    ${CMAKE_BINARY_DIR}/tests/assets/taskmonitor_var1.conf)

configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/taskmonitor_var2.conf
    ${CMAKE_BINARY_DIR}/tests/assets/taskmonitor_var2.conf)
configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/taskmonitor_var3.conf
    ${CMAKE_BINARY_DIR}/tests/assets/taskmonitor_var3.conf)
configure_file(
    ${CMAKE_SOURCE_DIR}/tests/assets/empty.conf
    ${CMAKE_BINARY_DIR}/tests/assets/empty.conf)


# The dummy sources provide the application and the collector used by the modules tests
add_library(taskmonitor-tests STATIC
    dummy/Application.cpp
    dummy/Client.cpp
    dummy/Collector.cpp
    dummy/Reader.cpp
    ${BINARY_SRC}
)
target_link_libraries(taskmonitor-tests
    PUBLIC
        ${BINARY_LIBS}
        ${GMOCK_LIBRARIES}
        ${GTEST_LIBRARIES}
)

# Add a test using the source file with the same name
function(add_module_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE taskmonitor-tests)
    add_test(NAME ${name} WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests COMMAND ${name})
    if(WITH_DEBUG_DEPLOY)
        install(TARGETS ${name} RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
endfunction()

# Uses the real application
add_executable(GTestApplication
    GTestApplication.cpp
    ${CMAKE_SOURCE_DIR}/source/Application.cpp
    ${BINARY_SRC}
)
target_link_libraries(GTestApplication
    PRIVATE
        ${BINARY_LIBS}
        ${GMOCK_LIBRARIES}
        ${GTEST_LIBRARIES}
)
add_test(NAME GTestApplication WORKING_DIRECTORY ${CMAKE_BINARY_DIR}/tests COMMAND GTestApplication)
if(WITH_DEBUG_DEPLOY)
    install(TARGETS GTestApplication RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
endif()

add_module_test(GTestOptions)
add_module_test(GTestHelpers)
add_module_test(GTestProcFile)
add_module_test(GTestDataSource)
add_module_test(GTestPackageWriter)
add_module_test(GTestStateManager)
add_module_test(GTestProcEntry)
add_module_test(GTestProcRegistry)
add_module_test(GTestSysProcStat)
add_module_test(GTestSysProcMemInfo)
add_module_test(GTestSysProcPressure)
add_module_test(GTestSysProcDiskStats)
add_module_test(GTestSysProcBuddyInfo)
add_module_test(GTestSysProcWireless)

if(WITH_STARTUP_DATA)
    add_module_test(GTestStartupData)
endif()

if(WITH_PROC_EVENT)
    add_module_test(GTestProcEvent)
endif()

if(WITH_PROC_ACCT)
    add_module_test(GTestProcAcct)
endif()

if(WITH_TCP_SERVER)
    add_module_test(GTestTCPInterface)
endif()

if(WITH_UDS_SERVER)
    add_module_test(GTestUDSInterface)
endif()

if(WITH_LOGGER)
    add_module_test(GTestSystemLogger)
    add_module_test(GTestLogAdapter)
    add_dependencies(GTestLogAdapter tkmLogAdapter)
    # The syslog parser is also tested directly
    target_sources(GTestLogAdapter PRIVATE ${CMAKE_SOURCE_DIR}/tools/logadapter/SyslogServer.cpp)
    target_include_directories(GTestLogAdapter PRIVATE ${CMAKE_SOURCE_DIR}/tools/logadapter)
    target_compile_definitions(GTestLogAdapter
        PRIVATE
            LOG_ADAPTER_PATH="$<TARGET_FILE:tkmLogAdapter>"
    )
endif()
