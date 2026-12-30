#pragma once

#include <cstdint>
#include <string>

// Una orden guardada, para mandarla a una terminal.
struct ComandoDto
{
    int64_t id = 0;
    std::string nombre;
    std::string orden;       // puede tener varias líneas
    int64_t servidorId = 0;  // 0: para todos
    bool ejecutar = true;    // con Intro al final; si no, solo se escribe
};
