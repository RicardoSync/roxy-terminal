#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "dto/archivo.h"
#include "dto/huella.h"

// Un lado del panel: este equipo o un servidor. Las respuestas llegan después,
// en el hilo de la interfaz.
class SistemaArchivos
{
public:
    using AlTerminar = std::function<void(const std::string& error)>;
    virtual ~SistemaArchivos() = default;
    // Sin carpeta, la de inicio.
    virtual void listar(const std::string& carpeta, std::function<void(ListadoDto)> alLlegar) = 0;
    virtual void crearCarpeta(const std::string& ruta, AlTerminar fin) = 0;
    virtual void renombrar(const std::string& de, const std::string& a, AlTerminar fin) = 0;
    virtual void eliminar(const std::string& ruta, AlTerminar fin) = 0;
    // Con `dentro`, también lo que contiene una carpeta; ver permisosDentro().
    virtual void cambiarPermisos(const std::string& ruta, uint32_t modo, bool dentro, AlTerminar fin) = 0;
};

// Los permisos de un archivo al cambiar los de la carpeta en que está: solo se
// puede ejecutar si ya se podía, como con la X de chmod.
inline uint32_t permisosDentro(uint32_t modo, uint32_t antes) { return antes & 0111 ? modo : modo & ~0111u; }

class ArchivosService
{
public:
    virtual ~ArchivosService() = default;
    virtual SistemaArchivos& local() = 0;
    virtual SistemaArchivos& remoto(int64_t servidorId) = 0;

    // Deja una llave pública en el servidor, para poder entrar con ella.
    virtual void instalarLlave(int64_t servidorId, const std::string& publica,
                               std::function<void(const std::string& error, bool yaEstaba)> fin) = 0;

    // Devuelve su número.
    virtual int64_t encolar(TransferenciaDto transferencia) = 0;
    virtual void cancelar(int64_t id) = 0;
    // Otra vez, desde el principio, una que falló o se canceló.
    virtual void reintentar(int64_t id) = 0;
    // Quita de la lista las que ya acabaron.
    virtual void limpiar() = 0;
    // Quita una, si ya acabó.
    virtual void quitar(int64_t id) = 0;
    virtual const std::vector<TransferenciaDto>& transferencias() const = 0;

    std::function<void()> alCambiar;
    std::function<void(const TransferenciaDto&)> alCompletar;
    // Al conectar, como en Sesion.
    std::function<void(const HuellaDto&, std::function<void(bool aceptar)> responder)> alPedirHuella;
    std::function<void(int64_t servidorId, const std::string& pregunta,
                       std::function<void(std::optional<std::string>)> responder)>
        alPedirSecreto;
};
