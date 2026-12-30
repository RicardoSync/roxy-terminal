#include "controller/llaves_controller.h"

#include "ui/clipboard.h"
#include "view/dialogo_llave.h"

using namespace cutefish;

LlavesController::LlavesController(Ventana& ventana, LlaveDao& llaves, ServidorDao& servidores, LlaveService& servicio,
                                   ArchivosService& archivos)
    : m_ventana(ventana)
    , m_llaves(llaves)
    , m_servidores(servidores)
    , m_servicio(servicio)
    , m_archivos(archivos)
    , m_archivo(&ventana.window())
{
    PaginaLlaves& p = ventana.llaves();
    p.alGenerar = [this] {
        m_ventana.mostrarDialogo(crearDialogoLlave(
            &m_ventana.window(), [this](const std::string& nombre, TipoLlave tipo, const std::string& frase) {
                for (const LlaveDto& l : m_llaves.listar()) {
                    if (l.nombre == nombre)
                        return std::string("Ya hay una llave con ese nombre.");
                }
                return guardar(m_servicio.generar(nombre, tipo, frase));
            }));
    };
    p.alImportar = [this] { m_archivo.open(); };
    p.alCopiar = [this](const LlaveDto& l) {
        ui::Clipboard::setText(l.publica);
        m_ventana.avisar("Llave pública copiada");
    };
    p.alPedirServidores = [this] { return m_servidores.listar(); };
    p.alInstalar = [this](const LlaveDto& l, int64_t id) { instalar(l, id); };
    p.alEliminar = [this](const LlaveDto& l) { eliminar(l); };
    m_archivo.setTitle("Importar llave privada");
    m_archivo.setAcceptLabel("Importar");
    m_archivo.onAccepted = [this](const std::vector<std::string>& rutas, const std::string&) {
        if (rutas.empty())
            return;
        if (const std::string error = guardar(m_servicio.importar(rutas.front())); !error.empty())
            m_ventana.avisar(error);
    };
    refrescar();
}

void LlavesController::refrescar() { m_ventana.llaves().setLlaves(m_llaves.listar()); }

std::string LlavesController::guardar(const LlaveCreadaDto& creada)
{
    if (creada.error.empty()) {
        try {
            m_llaves.guardar(creada.llave, creada.privada);
        } catch (const std::exception& e) {
            return e.what();
        }
        refrescar();
    }
    return creada.error;
}

void LlavesController::instalar(const LlaveDto& llave, int64_t servidorId)
{
    const auto s = m_servidores.buscar(servidorId);
    if (!s)
        return;
    m_ventana.avisar("Instalando la llave en «" + s->nombre() + "»…");
    m_archivos.instalarLlave(servidorId, llave.publica, [this, llave, servidorId](const std::string& error, bool yaEstaba) {
        auto s = m_servidores.buscar(servidorId);
        if (!error.empty() || !s) {
            m_ventana.avisar(error);
            return;
        }
        if (s->autenticacion == Autenticacion::Llave && s->llaveId == llave.id) {
            m_ventana.avisar(yaEstaba ? "La llave ya estaba en «" + s->nombre() + "»" : "Llave instalada en «" + s->nombre() + "»");
            return;
        }
        m_ventana.preguntar(yaEstaba ? "La llave ya estaba en el servidor" : "Llave instalada",
                            "¿Entrar en «" + s->nombre() + "» con «" + llave.nombre
                                + "» a partir de ahora? Se borrará la contraseña guardada.",
                            "Usar la llave", [this, llave, servidorId] {
                                auto s = m_servidores.buscar(servidorId);
                                if (!s || !m_llaves.buscar(llave.id))
                                    return;
                                s->autenticacion = Autenticacion::Llave;
                                s->llaveId = llave.id;
                                m_ventana.intentar([&] { m_servidores.guardar(*s, {}); });
                                if (alCambiar)
                                    alCambiar();
                            }, false);
    });
}

void LlavesController::eliminar(const LlaveDto& llave)
{
    std::string usan;
    for (const ServidorDto& s : m_servidores.listar()) {
        if (s.autenticacion == Autenticacion::Llave && s.llaveId == llave.id)
            usan += (usan.empty() ? "" : ", ") + s.nombre();
    }
    if (!usan.empty()) {
        m_ventana.avisar("«" + llave.nombre + "» está en uso. Cámbiala antes en: " + usan);
        return;
    }
    m_ventana.preguntar("¿Eliminar la llave «" + llave.nombre + "»?",
                        "Si no tienes otra copia, no podrás recuperarla ni entrar con ella.", "Eliminar",
                        [this, id = llave.id] {
                            m_ventana.intentar([&] { m_llaves.eliminar(id); });
                            refrescar();
                        });
}
