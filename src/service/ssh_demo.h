#pragma once

#include "service/ssh_service.h"

// Sesiones de mentira para probar las pantallas: no abre ninguna conexión.
class SshDemo : public SshService
{
public:
    std::unique_ptr<Sesion> crear(const ServidorDto& servidor) override;
};
