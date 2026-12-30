#pragma once

#include <optional>
#include <string>
#include <vector>

#include "dto/huella.h"

class HuellaDao
{
public:
    virtual ~HuellaDao() = default;
    virtual std::vector<HuellaDto> listar() = 0;
    virtual std::optional<HuellaDto> buscar(const std::string& host, int puerto) = 0;
    // Reemplaza la que hubiera para ese host y puerto.
    virtual void guardar(const HuellaDto& huella) = 0;
    virtual void eliminar(const std::string& host, int puerto) = 0;
};
