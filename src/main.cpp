#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>

#include "base/paths.h"
#include "controller/aplicacion_controller.h"
#include "dao/memoria_dao.h"
#include "dao/sqlite_dao.h"
#include "service/archivos_demo.h"
#include "service/archivos_real.h"
#include "service/llave_demo.h"
#include "service/llave_real.h"
#include "service/llavero.h"
#include "service/ssh_demo.h"
#include "service/ssh_real.h"
#include "ui/application.h"
#include "util/texto.h"
#include "version.h"

using namespace cutefish;

namespace {

// Servidores de ejemplo, y nada sale a la red ni se guarda.
struct Demostracion
{
    ServidorMemoriaDao servidores;
    LlaveMemoriaDao llaves;
    HuellaMemoriaDao huellas;
    PreferenciasMemoriaDao preferencias;
    ComandoMemoriaDao comandos;
    SshDemo ssh;
    ArchivosDemo archivos;
    LlaveDemo servicioLlaves;
    AplicacionController aplicacion {{servidores, llaves, huellas, preferencias, comandos, ssh, archivos, servicioLlaves}};
};

struct Real
{
    explicit Real(const std::string& archivo, const std::string& clave) : base(archivo, clave) {}
    BaseDatos base;
    ServidorSqliteDao servidores {base};
    LlaveSqliteDao llaves {base};
    HuellaSqliteDao huellas {base};
    PreferenciasSqliteDao preferencias {base};
    ComandoSqliteDao comandos {base};
    SshReal ssh {servidores, llaves};
    ArchivosReal archivos {servidores, llaves};
    LlaveReal servicioLlaves;
    AplicacionController aplicacion {{servidores, llaves, huellas, preferencias, comandos, ssh, archivos, servicioLlaves, &base}};
};

// Abre los datos con la clave del llavero y, con ellos, la ventana.
class Arranque
{
public:
    Arranque(ui::Application& app, const std::string& carpeta)
        : m_app(app)
    {
        std::error_code e;
        std::filesystem::create_directories(carpeta, e);
        std::filesystem::permissions(carpeta, std::filesystem::perms::owner_all, e);
        m_archivo = carpeta + "/datos.db";
    }

    void empezar()
    {
        m_llavero.leer([this](const Llavero::Respuesta& r) {
            std::error_code e;
            const bool hay = std::filesystem::exists(m_archivo, e);
            if (!r.error.empty())
                preguntar("No se pudieron abrir tus datos", r.error + " Ahí está la clave que los descifra.", "Reintentar",
                          [this] { empezar(); });
            else if (r.clave.empty() && hay)
                ofrecerApartar("Su clave ya no está en el llavero del sistema, y sin ella no se pueden descifrar.");
            else
                abrir(r.clave);
        });
    }

private:
    void abrir(std::string clave)
    {
        try {
            if (clave.empty()) {
                clave = BaseDatos::claveNueva();
                // Antes la clave que los datos: al revés podrían quedar cerrados.
                if (const std::string error = m_llavero.guardar(clave); !error.empty())
                    throw ErrorBase(error);
            }
            m_real.emplace(m_archivo, clave);
        } catch (const ErrorClave& e) {
            texto::olvidar(clave);
            ofrecerApartar(e.what());
            return;
        } catch (const std::exception& e) {
            texto::olvidar(clave);
            preguntar("No se pudieron abrir tus datos", e.what(), "Reintentar", [this] { empezar(); });
            return;
        }
        texto::olvidar(clave);
        m_real->aplicacion.alSalir = [this] { m_app.quit(); };
        m_real->aplicacion.ventana().window().show();
    }

    void ofrecerApartar(const std::string& motivo)
    {
        preguntar("No se pudieron abrir tus datos",
                  motivo + " Puedes empezar de cero: el archivo anterior se conserva aparte, en la misma carpeta.",
                  "Empezar de cero", [this] { apartar(); });
    }

    void apartar()
    {
        std::error_code e;
        std::string destino;
        for (int n = 1; destino.empty() || std::filesystem::exists(destino, e); ++n)
            destino = m_archivo + ".anterior-" + std::to_string(n);
        std::filesystem::rename(m_archivo, destino, e);
        empezar();
    }

    void preguntar(const std::string& titulo, const std::string& texto, const std::string& boton, std::function<void()> si)
    {
        m_pregunta = std::make_unique<ui::ConfirmDialog>(nullptr, titulo, texto);
        m_pregunta->setConfirmText(boton);
        m_pregunta->setCancelText("Salir");
        m_pregunta->onAccepted = [si = std::move(si)] { luego(si); };
        m_pregunta->onRejected = [this] { m_app.quit(); };
        m_pregunta->show();
    }

    ui::Application& m_app;
    std::string m_archivo;
    Llavero m_llavero;
    std::unique_ptr<ui::ConfirmDialog> m_pregunta;
    std::optional<Real> m_real;
};

} // namespace

int main(int argc, char** argv)
{
    bool demo = false;
    std::string carpeta;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--demo") == 0)
            demo = true;
        else if (std::strcmp(argv[i], "--datos") == 0 && i + 1 < argc)
            carpeta = argv[++i];
    }
    ui::Application app(argc, argv);
    app.setApplicationId("roxy-terminal");
    if (demo) {
        Demostracion d;
        d.aplicacion.ventana().setNota("Demostración: datos de ejemplo, nada se guarda ni se conecta.");
        d.aplicacion.alSalir = [&app] { app.quit(); };
        d.aplicacion.ventana().window().show();
        return app.run();
    }
    if (carpeta.empty())
        carpeta = carpetaDeDatos(base::paths::dataHome());
    Arranque arranque(app, carpeta);
    arranque.empezar();
    return app.run();
}
