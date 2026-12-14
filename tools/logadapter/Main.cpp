/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2026
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     LogAdapter main
 * @details   Send the lines read from standard input to taskmonitor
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
#include <string>

using tkm::logadapter::LogAdapter;
using tkm::msg::logger::LogEntry;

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
  stream << "tkmLogAdapter: send the lines from standard input to the taskmonitor logger\n"
         << "Version: " << TKM_VERSION << " libtkm: " << TKMLIB_VERSION << "\n\n"
         << "Usage: tkmLogAdapter --app <name> [OPTIONS]\n"
         << "Example: echo 'This is my log line' | tkmLogAdapter --app echo --prio Info\n\n"
         << "     --app, -a    <string> Application name\n"
         << "     --prio, -p   <string> Log level: Verbose, Debug, Info, Notice, Warn, Error,\n"
         << "                           Fatal (default Info)\n"
         << "     --socket, -s <string> TaskMonitor logger socket path\n"
         << "                           (default /run/taskmonitor/logger.sock)\n"
         << "     --help, -h            Print this help\n";
}

auto main(int argc, char **argv) -> int
{
  const struct option longopts[] = {{"app", required_argument, nullptr, 'a'},
                                    {"prio", required_argument, nullptr, 'p'},
                                    {"socket", required_argument, nullptr, 's'},
                                    {"help", no_argument, nullptr, 'h'},
                                    {nullptr, 0, nullptr, 0}};
  std::string appName;
  std::string priorityName = "info";
  std::string socketPath = "/run/taskmonitor/logger.sock";
  int c;

  while ((c = getopt_long(argc, argv, "a:p:s:h", longopts, nullptr)) != -1) {
    switch (c) {
    case 'a':
      appName = optarg;
      break;
    case 'p':
      priorityName = optarg;
      break;
    case 's':
      socketPath = optarg;
      break;
    case 'h':
      printUsage(std::cout);
      return EXIT_SUCCESS;
    default:
      printUsage(std::cerr);
      return EXIT_FAILURE;
    }
  }

  if (appName.empty() || (optind < argc)) {
    std::cerr << (appName.empty() ? "The application name is required" : "Unexpected argument")
              << "\n\n";
    printUsage(std::cerr);
    return EXIT_FAILURE;
  }

  // The priority names in the interface are lower case
  auto priority = LogEntry::info;
  std::transform(priorityName.begin(), priorityName.end(), priorityName.begin(), [](char value) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(value)));
  });
  if (!LogEntry::Priority_Parse(priorityName, &priority)) {
    std::cerr << "Unknown log level '" << priorityName << "'\n\n";
    printUsage(std::cerr);
    return EXIT_FAILURE;
  }

  try {
    TKMLIB_CHECK_VERSION;

    LogAdapter app(appName, priority, socketPath);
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
