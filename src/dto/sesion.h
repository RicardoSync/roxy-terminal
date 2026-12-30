#pragma once

#include <string>

enum class FaseSesion { Conectando, Conectada, Error, Desconectada };

struct EstadoSesionDto
{
    FaseSesion fase = FaseSesion::Conectando;
    std::string mensaje;
};
