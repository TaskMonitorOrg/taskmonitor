# Send logs from standard input, systemd journal or syslogd to the taskmonitor logger socket
add_executable(tkmLogAdapter
    LogAdapter.cpp
    Main.cpp
    SyslogServer.cpp
    Utf8.cpp
)

if(WITH_SYSTEMD)
    target_sources(tkmLogAdapter PRIVATE JournalReader.cpp)
endif()

target_link_libraries(tkmLogAdapter
    PRIVATE
        BSWInfra
        pthread
        ${LIBTKM_WRAP}
        ${LIBPROTOBUF_WRAP}
        ${LIBSYSTEMD_WRAP}
)

target_compile_definitions(tkmLogAdapter PRIVATE TKM_VERSION="${PROJECT_VERSION}")

install(TARGETS tkmLogAdapter RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
