#pragma once

#include <string>

struct PreferenciasDto
{
    std::string fuente; // vacío: la monoespaciada del sistema
    double tamanoFuente = 11;
    int esquema = 0; // índice en esquemas()
    bool confirmarCierre = true;
    bool mostrarOcultos = false; // los archivos que empiezan por punto
};
