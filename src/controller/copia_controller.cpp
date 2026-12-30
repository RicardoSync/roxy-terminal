#include "controller/copia_controller.h"

#include "util/texto.h"
#include "version.h"
#include "view/dialogo_clave.h"
#include "view/dialogo_texto.h"

using namespace cutefish;

namespace {

std::string cuantos(int n, const char* uno, const char* varios) { return std::to_string(n) + " " + (n == 1 ? uno : varios); }

} // namespace

CopiaController::CopiaController(Ventana& ventana, BaseDatos* base)
    : m_ventana(ventana)
    , m_base(base)
    , m_guardar(&ventana.window())
    , m_abrir(&ventana.window())
{
    m_guardar.setMode(ui::FileChooser::Mode::SaveFile);
    m_guardar.setTitle("Exportar copia de seguridad");
    m_guardar.setAcceptLabel("Exportar");
    m_guardar.setCurrentFile(std::string(version::kNombre) + ".copia");
    m_guardar.onAccepted = [this](const std::vector<std::string>& rutas, const std::string&) {
        if (!rutas.empty())
            exportar(rutas.front());
    };
    m_abrir.setTitle("Importar copia de seguridad");
    m_abrir.setAcceptLabel("Importar");
    m_abrir.onAccepted = [this](const std::vector<std::string>& rutas, const std::string&) {
        if (!rutas.empty())
            importar(rutas.front());
    };
    ventana.ajustes().setCopiaDisponible(base != nullptr);
    ventana.ajustes().alExportar = [this] { m_guardar.open(); };
    ventana.ajustes().alImportar = [this] { m_abrir.open(); };
}

void CopiaController::exportar(std::string archivo)
{
    m_ventana.mostrarDialogo(crearDialogoClave(
        &m_ventana.window(), "Proteger la copia",
        "Llevará tus servidores, contraseñas, llaves y comandos. Sin esta contraseña no se podrá abrir, y no hay forma de recuperarla.",
        "Exportar", [this, archivo = std::move(archivo)](const std::string& clave) {
            try {
                m_base->exportar(archivo, clave);
            } catch (const ErrorBase& e) {
                return std::string(e.what());
            }
            m_ventana.avisar("Copia guardada en «" + ruta::nombre(archivo) + "»");
            return std::string();
        }));
}

void CopiaController::importar(const std::string& archivo)
{
    m_ventana.mostrarDialogo(crearDialogoTexto(
        &m_ventana.window(), "Importar copia", "Contraseña de la copia", {}, "Importar",
        [this, archivo](const std::string& clave) {
            BaseDatos::Importado n;
            try {
                n = m_base->importar(archivo, clave);
            } catch (const ErrorBase& e) {
                return std::string(e.what());
            }
            if (alCambiar)
                alCambiar();
            m_ventana.avisar(n.servidores + n.llaves + n.comandos == 0
                                 ? "No había nada nuevo en la copia"
                                 : "Añadidos: " + cuantos(n.servidores, "servidor", "servidores") + ", "
                                       + cuantos(n.llaves, "llave", "llaves") + " y "
                                       + cuantos(n.comandos, "comando", "comandos"));
            return std::string();
        }, true));
}
