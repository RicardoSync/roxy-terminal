#include "controller/comandos_controller.h"

#include "view/dialogo_comando.h"

ComandosController::ComandosController(Ventana& ventana, ComandoDao& comandos, ServidorDao& servidores, SesionesController& sesiones)
    : m_ventana(ventana)
    , m_comandos(comandos)
    , m_servidores(servidores)
    , m_sesiones(sesiones)
{
    PaginaComandos& p = ventana.comandos();
    p.alNuevo = [this] { editar({}); };
    p.alEditar = [this](const ComandoDto& c) { editar(c); };
    p.alEnviar = [this](const ComandoDto& c) { enviar(c); };
    p.alEliminar = [this](const ComandoDto& c) {
        m_ventana.preguntar("¿Eliminar «" + c.nombre + "»?", "Se borrará de la lista de comandos.", "Eliminar", [this, id = c.id] {
            m_ventana.intentar([&] { m_comandos.eliminar(id); });
            refrescar();
        });
    };
    PaginaTerminales& t = ventana.terminales();
    t.alPedirComandos = [this] {
        const int64_t servidor = m_sesiones.servidorActual();
        std::vector<ComandoDto> r = m_comandos.listar();
        std::erase_if(r, [servidor](const ComandoDto& c) { return c.servidorId != 0 && c.servidorId != servidor; });
        return r;
    };
    t.alComando = [this](const ComandoDto& c) { enviar(c); };
    t.alVerComandos = [this] { m_ventana.abrirSeccion("comandos"); };
    refrescar();
}

void ComandosController::refrescar()
{
    std::vector<PaginaComandos::Fila> filas;
    for (const ComandoDto& c : m_comandos.listar()) {
        const auto s = c.servidorId ? m_servidores.buscar(c.servidorId) : std::nullopt;
        filas.push_back({c, s ? "Solo " + s->nombre() : "Todos los servidores"});
    }
    m_ventana.comandos().setComandos(filas);
}

void ComandosController::editar(const ComandoDto& comando)
{
    m_ventana.mostrarDialogo(crearDialogoComando(&m_ventana.window(), comando, m_servidores.listar(), [this](ComandoDto c) {
        if (c.orden.empty())
            return std::string("Escribe el comando.");
        if (c.nombre.empty())
            c.nombre = c.orden.substr(0, c.orden.find('\n'));
        try {
            m_comandos.guardar(c);
        } catch (const std::exception& e) {
            return std::string(e.what());
        }
        refrescar();
        return std::string();
    }));
}

void ComandosController::enviar(const ComandoDto& c)
{
    const int64_t servidor = m_sesiones.servidorActual();
    if (servidor == 0) {
        m_ventana.avisar("Conéctate antes a un servidor.");
        return;
    }
    // Desde la página se podría mandar al servidor equivocado.
    if (c.servidorId != 0 && c.servidorId != servidor) {
        const auto s = m_servidores.buscar(c.servidorId);
        m_ventana.avisar("Ese comando es solo para «" + (s ? s->nombre() : "") + "», y la terminal que se ve es de otro.");
        return;
    }
    m_ventana.abrirSeccion("terminales");
    m_sesiones.enviar(c.orden, c.ejecutar);
}
