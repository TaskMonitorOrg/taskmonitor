/*-
 * SPDX-License-Identifier: MIT
 *-
 * @date      2021-2025
 * @author    Alin Popa <alin.popa@triboo-tech.ro>
 * @copyright MIT
 * @brief     Application Class
 * @details   Main application class
 *-
 */

#include "../tests/dummy/Application.h"
#include "Exceptions.h"

namespace tkm::monitor
{

Application *Application::appInstance = nullptr;

Application::Application(const std::string &name,
                         const std::string &description,
                         const std::string &configFile)
: bswi::app::IApplication(name, description)
{
  if (Application::appInstance != nullptr) {
    throw bswi::except::SingleInstance();
  }
  appInstance = this;
  m_options = std::make_shared<Options>(configFile);
}

} // namespace tkm::monitor
