#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ui/dialog_window.h"

// Una contraseña nueva, escrita dos veces. `alAceptar` devuelve el error que se
// debe mostrar; vacío cierra el diálogo.
std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoClave(cutefish::ui::Window* ventana, const std::string& titulo, const std::string& texto,
                  const std::string& boton, std::function<std::string(const std::string&)> alAceptar);
