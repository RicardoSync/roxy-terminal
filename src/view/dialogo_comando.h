#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "dto/comando.h"
#include "dto/servidor.h"
#include "ui/dialog_window.h"

// Crear o editar un comando. `alGuardar` devuelve el error que se debe mostrar.
std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoComando(cutefish::ui::Window* ventana, const ComandoDto& comando, const std::vector<ServidorDto>& servidores,
                    std::function<std::string(const ComandoDto&)> alGuardar);
