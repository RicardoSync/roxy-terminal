#pragma once

#include <vector>

#include "dto/comando.h"

class ComandoDao
{
public:
    virtual ~ComandoDao() = default;
    virtual std::vector<ComandoDto> listar() = 0;
    virtual int64_t guardar(const ComandoDto& comando) = 0;
    virtual void eliminar(int64_t id) = 0;
};
