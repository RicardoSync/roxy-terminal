#include "service/validacion.h"

#include <algorithm>
#include <charconv>

namespace validacion {

int puerto(const std::string& texto)
{
    int n = 0;
    const char* fin = texto.data() + texto.size();
    const auto r = std::from_chars(texto.data(), fin, n);
    return r.ec == std::errc() && r.ptr == fin && n >= 1 && n <= 65535 ? n : -1;
}

std::string servidor(const ServidorDto& s)
{
    // Los guiones iniciales se confundirían con opciones de línea de órdenes.
    const auto raro = [](const std::string& t) {
        return t.starts_with('-') || std::ranges::any_of(t, [](unsigned char c) { return c <= ' ' || c == 127; });
    };
    if (s.host.empty())
        return "Escribe la IP o el dominio.";
    if (raro(s.host) || s.host.find_first_of("/@") != std::string::npos)
        return "La IP o el dominio no es válido.";
    if (s.puerto < 1 || s.puerto > 65535)
        return "El puerto debe estar entre 1 y 65535.";
    if (s.usuario.empty())
        return "Escribe el usuario.";
    if (raro(s.usuario))
        return "El usuario no es válido.";
    if (s.autenticacion == Autenticacion::Llave && s.llaveId == 0)
        return "Elige una llave, o crea una en la sección Llaves.";
    return {};
}

std::string nombreArchivo(const std::string& nombre)
{
    if (nombre.empty())
        return "Escribe un nombre.";
    if (nombre == "." || nombre == ".." || nombre.find('/') != std::string::npos)
        return "Ese nombre no es válido.";
    return {};
}

} // namespace validacion
