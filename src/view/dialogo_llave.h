#pragma once

#include <functional>
#include <memory>
#include <string>

#include "dto/llave.h"
#include "ui/dialog_window.h"

std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoLlave(cutefish::ui::Window* ventana,
                  std::function<std::string(const std::string& nombre, TipoLlave tipo, const std::string& frase)> alGenerar);
