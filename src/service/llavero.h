#pragma once

#include <functional>
#include <memory>
#include <string>

// El llavero del sistema (org.freedesktop.secrets), que se abre con la sesión.
// Guarda la clave de la base de datos y nada más.
class Llavero
{
public:
    // `atributo` distingue unas claves de otras; las pruebas usan la suya.
    explicit Llavero(std::string atributo = "base");
    ~Llavero();
    Llavero(const Llavero&) = delete;
    Llavero& operator=(const Llavero&) = delete;

    struct Respuesta
    {
        std::string error; // vacío si se pudo leer
        std::string clave; // vacía si no hay ninguna guardada
    };
    // Si está cerrado, el sistema pide al usuario que lo abra. Contesta una
    // vez, después.
    void leer(std::function<void(Respuesta)> alLlegar);
    // Llamar solo después de leer(). Devuelve el error, o nada.
    std::string guardar(const std::string& clave);
    void eliminar();

private:
    struct Datos;
    std::unique_ptr<Datos> m_d;
};
