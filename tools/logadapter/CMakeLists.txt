# Send the lines read from standard input to the taskmonitor logger socket
add_executable(tkmLogAdapter
    LogAdapter.cpp
    LogSender.cpp
    Main.cpp
)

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
