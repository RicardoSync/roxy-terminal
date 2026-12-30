#include "controller/aplicacion_controller.h"

#include "base/mime_apps.h"
#include "ui/keys.h"
#include "version.h"
#include "view/acerca.h"

using namespace cutefish;

AplicacionController::AplicacionController(const Dependencias& d)
    : m_ajustes(m_ventana, d.preferencias)
    , m_huellas(m_ventana, d.huellas)
    , m_llaves(m_ventana, d.llaves, d.servidores, d.servicioLlaves, d.archivos)
    , m_servidores(m_ventana, d.servidores, d.llaves)
    , m_archivos(m_ventana, d.archivos, d.servidores, m_huellas, m_ajustes, d.abrir)
    , m_sesiones(m_ventana, d.ssh, d.servidores, m_huellas, m_ajustes)
    , m_comandos(m_ventana, d.comandos, d.servidores, m_sesiones)
    , m_copia(m_ventana, d.base)
{
    m_servidores.alConectar = [this](const ServidorDto& s) { m_sesiones.abrir(s); };
    m_servidores.alArchivos = [this](int64_t id) { m_archivos.abrir(id); };
    m_servidores.alCambiar = [this] {
        m_archivos.refrescar();
        m_comandos.refrescar();
    };
    m_llaves.alCambiar = [this] {
        m_servidores.refrescar();
        m_archivos.refrescar();
    };
    m_sesiones.alConectar = [this] { m_servidores.refrescar(); };

    m_copia.alCambiar = [this] {
        m_llaves.refrescar();
        m_huellas.refrescar();
        m_servidores.refrescar();
        m_archivos.refrescar();
        m_comandos.refrescar();
    };

    m_ventana.ajustes().alAcerca = [this] {
        m_ventana.mostrarDialogo(crearAcerca(&m_ventana.window(), [](const std::string& url) {
            base::mimeapps::openUri(url, {}, [](bool) {});
        }));
    };

    ui::Window& w = m_ventana.window();
    // Con Mayús: Ctrl y una letra sola es de lo que corra en la terminal.
    constexpr uint32_t kAtajo = ui::ControlModifier | ui::ShiftModifier;
    w.addShortcut(kAtajo, ui::key::letter('N'), [this] { m_servidores.editar({}); });
    w.addShortcut(kAtajo, ui::key::letter('W'), [this] { m_sesiones.cerrarActual(); });
    w.addShortcut(kAtajo, ui::key::letter('P'), [this] {
        if (m_ventana.seccion() == "terminales")
            m_ventana.terminales().abrirComandos();
    });
    w.addShortcut(ui::ControlModifier, ui::key::PageDown, [this] { m_ventana.terminales().siguiente(1); });
    w.addShortcut(ui::ControlModifier, ui::key::PageUp, [this] { m_ventana.terminales().siguiente(-1); });
    w.onCloseRequested = [this] { salir(); };
}

void AplicacionController::salir()
{
    const auto fin = [this] {
        if (alSalir)
            alSalir();
    };
    const int n = m_sesiones.conectadas();
    const std::vector<std::string> pendientes = m_archivos.sinGuardar();
    if (!pendientes.empty())
        m_ventana.preguntar(std::string("¿Salir de ") + version::kNombre + "?",
                            (pendientes.size() == 1 ? "Hay cambios en «" + pendientes.front() + "»"
                                                    : "Hay cambios en " + std::to_string(pendientes.size()) + " archivos")
                                + " que aún no están en el servidor y se perderán.", "Salir", fin);
    else if (m_archivos.transfiriendo())
        m_ventana.preguntar(std::string("¿Salir de ") + version::kNombre + "?",
                            "Hay archivos copiándose y quedarán a medias.", "Salir", fin);
    else if (n > 0 && m_ajustes.preferencias().confirmarCierre)
        m_ventana.preguntar(std::string("¿Salir de ") + version::kNombre + "?",
                            n == 1 ? "Hay una sesión conectada y se cerrará."
                                   : "Hay " + std::to_string(n) + " sesiones conectadas y se cerrarán.",
                            "Salir", fin);
    else
        fin();
}
