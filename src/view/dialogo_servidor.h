#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "dto/llave.h"
#include "dto/servidor.h"
#include "ui/dialog_window.h"

// Devuelve el error que se debe mostrar; vacío cierra el diálogo. Sin
// contraseña quiere decir que no se tocó la que ya estaba guardada.
using AlGuardarServidor = std::function<std::string(const ServidorDto&, const std::optional<std::string>& contrasena)>;

std::unique_ptr<cutefish::ui::DialogWindow> crearDialogoServidor(cutefish::ui::Window* ventana,
                                                                 const ServidorDto& servidor,
                                                                 const std::vector<LlaveDto>& llaves,
                                                                 AlGuardarServidor alGuardar);
