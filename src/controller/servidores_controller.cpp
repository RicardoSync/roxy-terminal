#include "controller/servidores_controller.h"

#include "service/validacion.h"
#include "util/texto.h"
#include "view/dialogo_servidor.h"

ServidoresController::ServidoresController(Ventana& ventana, ServidorDao& servidores, LlaveDao& llaves)
    : m_ventana(ventana)
    , m_servidores(servidores)
    , m_llaves(llaves)
{
    PaginaServidores& p = ventana.servidores();
    p.alNuevo = [this] { editar({}); };
    p.alConectar = [this](int64_t id) {
        if (const auto s = m_servidores.buscar(id); s && alConectar)
            alConectar(*s);
    };
    p.alArchivos = [this](int64_t id) {
        if (alArchivos)
            alArchivos(id);
    };
    p.alEditar = [this](int64_t id) {
        if (const auto s = m_servidores.buscar(id))
            editar(*s);
    };
    p.alDuplicar = [this](int64_t id) {
        auto s = m_servidores.buscar(id);
        if (!s)
            return;
        s->etiqueta = s->nombre() + " (copia)";
        s->id = 0;
        s->ultimaConexion = 0;
        m_ventana.intentar([&] { m_servidores.guardar(*s, m_servidores.contrasena(id)); });
        cambio();
    };
    p.alEliminar = [this](int64_t id) {
        const auto s = m_servidores.buscar(id);
        if (!s)
            return;
        m_ventana.preguntar("¿Eliminar «" + s->nombre() + "»?",
                            "Se borrarán su configuración y su contraseña guardada. El servidor no se toca.", "Eliminar",
                            [this, id] {
                                m_ventana.intentar([&] { m_servidores.eliminar(id); });
                                cambio();
                            });
    };
    refrescar();
}

void ServidoresController::refrescar() { m_ventana.servidores().setServidores(m_servidores.listar()); }

void ServidoresController::cambio()
{
    refrescar();
    if (alCambiar)
        alCambiar();
}

void ServidoresController::editar(const ServidorDto& servidor)
{
    m_ventana.mostrarDialogo(crearDialogoServidor(
        &m_ventana.window(), servidor, m_llaves.listar(),
        [this](const ServidorDto& s, const std::optional<std::string>& contrasena) {
            std::string error = validacion::servidor(s);
            if (!error.empty())
                return error;
            try {
                m_servidores.guardar(s, contrasena);
            } catch (const std::exception& e) {
                return std::string(e.what());
            }
            cambio();
            return std::string();
        }));
}
