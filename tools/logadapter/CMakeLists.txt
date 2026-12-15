# Send logs from standard input, systemd journal or syslogd to the taskmonitor logger socket
add_executable(tkmlogadapter
    LogAdapter.cpp
    Main.cpp
    SyslogServer.cpp
    Utf8.cpp
)

if(WITH_SYSTEMD)
    target_sources(tkmlogadapter PRIVATE JournalReader.cpp)
endif()

target_link_libraries(tkmlogadapter
    PRIVATE
        BSWInfra
        pthread
        ${LIBTKM_WRAP}
        ${LIBPROTOBUF_WRAP}
        ${LIBSYSTEMD_WRAP}
)

target_compile_definitions(tkmlogadapter PRIVATE TKM_VERSION="${PROJECT_VERSION}")

install(TARGETS tkmlogadapter RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
