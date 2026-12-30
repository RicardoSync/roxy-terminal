#pragma once

#include "service/llave_service.h"

// No genera criptografía ni lee el archivo: inventa datos marcados como falsos.
class LlaveDemo : public LlaveService
{
public:
    LlaveCreadaDto generar(const std::string& nombre, TipoLlave tipo, const std::string& frase) override;
    LlaveCreadaDto importar(const std::string& archivo) override;
};
