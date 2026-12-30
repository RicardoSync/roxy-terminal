#pragma once

#include <cstdint>
#include <string>

enum class Autenticacion { Contrasena, Llave };

// La contraseña no viaja aquí: se pide aparte al DAO, solo al conectar.
struct ServidorDto
{
    int64_t id = 0; // 0: todavía sin guardar
    std::string etiqueta;
    std::string host;
    int puerto = 22;
    std::string usuario;
    Autenticacion autenticacion = Autenticacion::Contrasena;
    int64_t llaveId = 0;
    int64_t ultimaConexion = 0; // hora Unix; 0: nunca

    std::string nombre() const { return etiqueta.empty() ? host : etiqueta; }
    std::string direccion() const
    {
        return usuario + "@" + host + (puerto == 22 ? "" : ":" + std::to_string(puerto));
    }
};
