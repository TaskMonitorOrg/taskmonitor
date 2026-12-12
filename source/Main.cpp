/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Main function
 * @details   Main function and signal handlers
 *-
 */

#include "Application.h"
#include "Logger.h"

#include <atomic>
#include <csignal>
#include <cstdlib>
#include <getopt.h>
#include <iostream>
#if __has_include(<filesystem>)
#include <filesystem>
namespace fs = std::filesystem;
#else
#include <experimental/filesystem>
namespace fs = std::experimental::filesystem;
#endif
#include <taskmonitor/taskmonitor.h>

using namespace tkm::monitor;

// The signal can be received on any thread and before the application is created
static std::atomic<tkm::monitor::Application *> appPointer = nullptr;
static volatile std::sig_atomic_t stopSignal = 0;

static void terminate(int signum)
{
  // Only async-signal-safe calls are allowed
  stopSignal = signum;
  if (auto *application = appPointer.load()) {
    application->stop();
  }
}

auto main(int argc, char **argv) -> int
{
  const char *config_path = nullptr;
  int long_index = 0;
  bool help = false;
  int c;

  struct option longopts[] = {{"config", required_argument, nullptr, 'c'},
                              {"help", no_argument, nullptr, 'h'},
                              {nullptr, 0, nullptr, 0}};

  while ((c = getopt_long(argc, argv, "c:h", longopts, &long_index)) != -1) {
    switch (c) {
    case 'c':
      config_path = optarg;
      break;
    case 'h':
    default:
      help = true;
      break;
    }
  }

  if (help) {
    std::cout << "TaskMonitor: monitor system resources\n"
              << "Version: " << tkmDefaults.getFor(Defaults::Default::Version)
              << " libtkm: " << TKMLIB_VERSION << "\n\n";
    std::cout << "Usage: taskmonitor [OPTIONS] \n\n";
    std::cout << "  General:\n";
    std::cout << "     --config, -c <string> Configuration file path\n";
    std::cout << "  Help:\n";
    std::cout << "     --help, -h             Print this help\n\n";

    ::exit(EXIT_SUCCESS);
  }

  ::signal(SIGPIPE, SIG_IGN);
  ::signal(SIGINT, terminate);
  ::signal(SIGTERM, terminate);

  try {
    TKMLIB_CHECK_VERSION;
  } catch (...) {
    std::cout << "The libtaskmonitor headers mismatch library" << '\n';
    ::exit(EXIT_FAILURE);
  }

  fs::path configPath(tkmDefaults.getFor(Defaults::Default::ConfPath));
  if (config_path != nullptr) {
    if (!fs::exists(config_path)) {
      std::cout << "Provided configuration file cannot be accesed: " << config_path << '\n';
      return EXIT_FAILURE;
    }
    configPath = std::string(config_path);
  }

  Application app("TaskMonitor", "TaskMonitor", configPath);
  appPointer = &app;
  if (stopSignal == 0) {
    app.run();
  }
  appPointer = nullptr;

  if (stopSignal != 0) {
    logInfo() << "Received signal " << stopSignal;
  }

  return EXIT_SUCCESS;
}
