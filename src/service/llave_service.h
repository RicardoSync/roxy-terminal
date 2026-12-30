#pragma once

#include <string>

#include "dto/llave.h"

struct LlaveCreadaDto
{
    std::string error; // vacío si se pudo
    LlaveDto llave;
    std::string privada;
};

class LlaveService
{
public:
    virtual ~LlaveService() = default;
    virtual LlaveCreadaDto generar(const std::string& nombre, TipoLlave tipo, const std::string& frase) = 0;
    virtual LlaveCreadaDto importar(const std::string& archivo) = 0;
};
