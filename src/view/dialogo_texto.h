#pragma once

#include <functional>
#include <memory>
#include <string>

#include "ui/dialog_window.h"

// Pide un solo dato, como el nombre de una carpeta. `alAceptar` devuelve el
// error que se debe mostrar; vacío cierra el diálogo.
// Con `secreto` no se ve lo que se escribe, y llega tal cual, sin recortar.
std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoTexto(cutefish::ui::Window* ventana, const std::string& titulo, const std::string& etiqueta,
                  const std::string& inicial, const std::string& boton,
                  std::function<std::string(const std::string&)> alAceptar, bool secreto = false);
