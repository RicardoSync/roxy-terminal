#pragma once

#include <cstdint>
#include <functional>
#include <string>

namespace texto {

std::string recortar(const std::string& s);
// Sin distinguir mayúsculas ni acentos.
bool contiene(const std::string& donde, const std::string& que);
std::string tamano(uint64_t bytes);
std::string duracion(double segundos); // «8 s», «3 min 20 s», «1 h 5 min»
std::string fecha(int64_t cuando);  // «29 dic 2026»
std::string cuando(int64_t cuando); // «Hoy, 14:05», «Ayer, 9:30» o la fecha
std::string hoy();
std::string permisos(uint32_t modo); // «rwxr-xr-x»
// Borra un secreto de la memoria.
void olvidar(std::string& s);
std::u32string aUtf32(const std::string& s);
std::string aUtf8(char32_t c);

} // namespace texto

namespace ruta {

std::string unir(const std::string& carpeta, const std::string& nombre);
std::string padre(const std::string& ruta);
std::string nombre(const std::string& ruta);

} // namespace ruta

// En la siguiente vuelta del bucle: para cambiar vistas desde sus propios eventos.
void luego(std::function<void()> tarea);
