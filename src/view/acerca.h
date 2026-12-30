#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ui/dialog_window.h"

// «Acerca de», con los datos de version.cpp.
std::unique_ptr<cutefish::ui::DialogWindow> crearAcerca(cutefish::ui::Window* ventana,
                                                        std::function<void(const std::string& url)> alAbrirWeb);
