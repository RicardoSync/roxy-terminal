#pragma once

#include "dto/preferencias.h"

class PreferenciasDao
{
public:
    virtual ~PreferenciasDao() = default;
    virtual PreferenciasDto leer() = 0;
    virtual void guardar(const PreferenciasDto& preferencias) = 0;
};
