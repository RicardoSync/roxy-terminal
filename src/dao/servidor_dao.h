#pragma once

#include <optional>
#include <string>
#include <vector>

#include "dto/servidor.h"

class ServidorDao
{
public:
    virtual ~ServidorDao() = default;
    virtual std::vector<ServidorDto> listar() = 0;
    virtual std::optional<ServidorDto> buscar(int64_t id) = 0;
    // Crea si el id es 0. Sin contraseña, se conserva la que hubiera.
    virtual int64_t guardar(const ServidorDto& servidor, const std::optional<std::string>& contrasena) = 0;
    virtual void eliminar(int64_t id) = 0;
    virtual std::string contrasena(int64_t id) = 0;
    virtual void marcarConexion(int64_t id, int64_t cuando) = 0;
};
