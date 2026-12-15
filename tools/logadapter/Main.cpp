/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogAdapter main
 * @details   Send logs from standard input, systemd journal or syslogd to taskmonitor
 *-
 */

#include "LogAdapter.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <getopt.h>
#include <iostream>
#include <map>
#include <string>

using tkm::logadapter::Input;
using tkm::logadapter::LogAdapter;
using tkm::logadapter::LogAdapterConfig;
using LogType = tkm::Logger::Message::Type;

static std::atomic<LogAdapter *> appPointer = nullptr;

static void terminate(int /*unused*/)
{
  // Only async-signal-safe calls are allowed
  if (auto *application = appPointer.load()) {
    application->stop();
  }
}

static void printUsage(std::ostream &stream)
{
  stream << "tkmLogAdapter: send logs to the taskmonitor logger\n"
         << "Version: " << TKM_VERSION << " libtkm: " << TKMLIB_VERSION << "\n\n"
         << "Usage: tkmLogAdapter --input STDIN --app <name> [OPTIONS]\n"
         << "       tkmLogAdapter --input JOURNALD [OPTIONS]\n"
         << "       tkmLogAdapter --input SYSLOGD [--address <host:port>] [OPTIONS]\n"
         << "Example: echo 'This is my log line' | tkmLogAdapter --input STDIN --app echo\n\n"
         << "     --input, -i  <string> Input type (required)\n"
         << "                           STDIN: send each line from standard input\n"
         << "                           JOURNALD: send the new entries from systemd journal"
#ifndef WITH_SYSTEMD
         << "\n                           (not available in this build)"
#endif
         << "\n"
         << "                           SYSLOGD: receive the messages forwarded by syslogd\n"
         << "     --app, -a    <string> Application name (required, only for STDIN)\n"
         << "     --prio, -p   <string> Log level: Verbose, Debug, Info, Notice, Warn, Error,\n"
         << "                           Fatal (default Info, only for STDIN)\n"
         << "     --address, -A <string> UDP address to receive syslogd messages, host:port\n"
         << "                           (default 127.0.0.1:514, only for SYSLOGD)\n"
         << "     --socket, -s <string> TaskMonitor logger socket path\n"
         << "                           (default /run/taskmonitor/logger.sock)\n"
         << "     --help, -h            Print this help\n";
}

static auto toLower(std::string text) -> std::string
{
  std::transform(text.begin(), text.end(), text.begin(), [](char value) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
  });
  return text;
}

static auto argumentError(const std::string &message) -> int
{
  std::cerr << message << "\n\n";
  printUsage(std::cerr);
  return EXIT_FAILURE;
}

auto main(int argc, char **argv) -> int
{
  const struct option longopts[] = {{"input", required_argument, nullptr, 'i'},
                                    {"app", required_argument, nullptr, 'a'},
                                    {"prio", required_argument, nullptr, 'p'},
                                    {"address", required_argument, nullptr, 'A'},
                                    {"socket", required_argument, nullptr, 's'},
                                    {"help", no_argument, nullptr, 'h'},
                                    {nullptr, 0, nullptr, 0}};
  const std::map<std::string, Input> inputs = {
      {"stdin", Input::StandardInput}, {"journald", Input::Journald}, {"syslogd", Input::Syslogd}};
  const std::map<std::string, LogType> priorities = {{"verbose", LogType::Verbose},
                                                     {"debug", LogType::Debug},
                                                     {"info", LogType::Info},
                                                     {"notice", LogType::Notice},
                                                     {"warn", LogType::Warn},
                                                     {"error", LogType::Error},
                                                     {"fatal", LogType::Fatal}};
  std::string inputName;
  std::string priorityName;
  LogAdapterConfig config;
  config.socketPath = "/run/taskmonitor/logger.sock";
  config.syslogAddress = "127.0.0.1:514";
  bool addressSet = false;
  int c;

  while ((c = getopt_long(argc, argv, "i:a:p:A:s:h", longopts, nullptr)) != -1) {
    switch (c) {
    case 'i':
      inputName = optarg;
      break;
    case 'a':
      config.appName = optarg;
      break;
    case 'p':
      priorityName = optarg;
      break;
    case 'A':
      config.syslogAddress = optarg;
      addressSet = true;
      break;
    case 's':
      config.socketPath = optarg;
      break;
    case 'h':
      printUsage(std::cout);
      return EXIT_SUCCESS;
    default:
      printUsage(std::cerr);
      return EXIT_FAILURE;
    }
  }

  if (optind < argc) {
    return argumentError("Unexpected argument '" + std::string(argv[optind]) + "'");
  }
  if (inputName.empty()) {
    return argumentError("The input type is required");
  }
  const auto input = inputs.find(toLower(inputName));
  if (input == inputs.end()) {
    return argumentError("Unknown input type '" + inputName + "'");
  }

  config.input = input->second;
  if (addressSet && (config.input != Input::Syslogd)) {
    return argumentError("The address is used only for the SYSLOGD input");
  }
  if (config.input != Input::StandardInput) {
#ifndef WITH_SYSTEMD
    if (config.input == Input::Journald) {
      return argumentError("The JOURNALD input requires a build with WITH_SYSTEMD");
    }
#endif
    if (!config.appName.empty() || !priorityName.empty()) {
      return argumentError("The application name and log level are provided by the input");
    }
  } else {
    if (config.appName.empty()) {
      return argumentError("The application name is required");
    }
    if (!priorityName.empty()) {
      const auto priority = priorities.find(toLower(priorityName));
      if (priority == priorities.end()) {
        return argumentError("Unknown log level '" + priorityName + "'");
      }
      config.type = priority->second;
    }
  }

  try {
    TKMLIB_CHECK_VERSION;

    LogAdapter app(config);
    appPointer = &app;
    ::signal(SIGINT, terminate);
    ::signal(SIGTERM, terminate);
    app.run();
    appPointer = nullptr;

    if (app.getLostCount() > 0) {
      std::cerr << "Lost " << app.getLostCount() << " log lines\n";
      return EXIT_FAILURE;
    }
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
