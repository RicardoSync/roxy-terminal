#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

#include "ui/dialog_window.h"

// Quién puede leer, escribir y ejecutar. Con `carpetas` se ofrece cambiar
// también lo de dentro.
std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoPermisos(cutefish::ui::Window* ventana, const std::string& que, uint32_t modo, bool carpetas,
                     std::function<void(uint32_t modo, bool dentro)> alAceptar);
