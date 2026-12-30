#pragma once

#include <string>
#include <vector>

// Los datos de la aplicación, en un solo sitio: los usan «Acerca de», los
// títulos y los avisos. Se editan en version.cpp.
namespace version {

struct Biblioteca
{
    std::string nombre;
    std::string version;
};

extern const char* const kNombre;
extern const char* const kNumero;
extern const char* const kDescripcion;
extern const char* const kDesarrollador;
// Vacíos mientras no se decidan: entonces no se muestran.
extern const char* const kLicencia;
extern const char* const kWeb;
// El archivo del logotipo: instalado, o junto al ejecutable.
std::string logotipo();

std::vector<Biblioteca> bibliotecas();

} // namespace version
