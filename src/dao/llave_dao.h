#pragma once

#include <optional>
#include <string>
#include <vector>

#include "dto/llave.h"

class LlaveDao
{
public:
    virtual ~LlaveDao() = default;
    virtual std::vector<LlaveDto> listar() = 0;
    virtual std::optional<LlaveDto> buscar(int64_t id) = 0;
    virtual int64_t guardar(const LlaveDto& llave, const std::string& privada) = 0;
    // Solo para conectar. Vacía si no está.
    virtual std::string privada(int64_t id) = 0;
    virtual void eliminar(int64_t id) = 0;
};
