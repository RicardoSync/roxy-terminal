#pragma once

#include <functional>
#include <memory>
#include <vector>

#include "dto/repetido.h"
#include "ui/dialog_window.h"

// Para elegir cuáles se reemplazan; los demás se omiten. `alAceptar` recibe uno
// por cada repetido, en el mismo orden. `otros` es cuántos se copian igualmente.
std::unique_ptr<cutefish::ui::DialogWindow>
crearDialogoRepetidos(cutefish::ui::Window* ventana, const std::vector<RepetidoDto>& repetidos, size_t otros,
                      std::function<void(const std::vector<bool>& reemplazar)> alAceptar);
