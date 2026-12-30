#pragma once

#include <functional>
#include <string>

// Abre un archivo de este equipo con otra aplicación; contesta con el error, o
// nada si se abrió.
using AbrirArchivo = std::function<void(const std::string& ruta, std::function<void(const std::string& error)> fin)>;

// Lo que es texto, con el editor de texto, sea página web o guion; el resto,
// con la aplicación elegida para su tipo.
void abrirArchivo(const std::string& ruta, std::function<void(const std::string& error)> fin);
// Por el nombre y por cómo empieza.
bool pareceTexto(const std::string& ruta);
