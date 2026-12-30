#pragma once

#include <string>

#include "dto/servidor.h"

namespace validacion {

// El primer problema, listo para mostrar; vacío si todo está bien.
std::string servidor(const ServidorDto& s);
// -1 si no es un puerto.
int puerto(const std::string& texto);
// Para archivos y carpetas nuevos.
std::string nombreArchivo(const std::string& nombre);

} // namespace validacion
