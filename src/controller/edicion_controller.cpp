#include "controller/edicion_controller.h"

#include <algorithm>
#include <filesystem>

#include <stdlib.h>
#include <sys/stat.h>

#include "util/texto.h"

using namespace std::chrono_literals;

namespace {
constexpr uint64_t kGrande = 30'000'000;
}

EdicionController::EdicionController(Ventana& ventana, ArchivosService& archivos, ServidorDao& servidores, AbrirArchivo abrir)
    : m_ventana(ventana)
    , m_archivos(archivos)
    , m_servidores(servidores)
    , m_abrir(std::move(abrir))
{
}

EdicionController::~EdicionController()
{
    for (const auto& e : m_ediciones) {
        e->vigia.reset();
        std::error_code error;
        std::filesystem::remove_all(e->carpeta, error);
    }
}

std::optional<EdicionController::Marca> EdicionController::marcar(const std::string& archivo)
{
    struct stat s {};
    if (stat(archivo.c_str(), &s) != 0 || !S_ISREG(s.st_mode))
        return {};
    return Marca {s.st_mtim.tv_sec, s.st_mtim.tv_nsec, uint64_t(s.st_size), uint64_t(s.st_ino)};
}

std::string EdicionController::servidor(const Edicion& e) const
{
    const auto s = m_servidores.buscar(e.servidorId);
    return s ? s->nombre() : "el servidor";
}

void EdicionController::abrir(int64_t servidorId, const std::string& remota, const EntradaDto& visto)
{
    const auto it = std::ranges::find_if(m_ediciones, [&](const auto& e) { return e->servidorId == servidorId && e->remota == remota; });
    if (it != m_ediciones.end()) {
        Edicion& e = **it;
        if (e.ocupada) {
            m_ventana.avisar("«" + ruta::nombre(remota) + "» se está copiando");
            return;
        }
        const auto ahora = marcar(e.local);
        const bool pendiente = e.lista && ahora && *ahora != e.guardada;
        // Lo que se cambió aquí y no se subió no se pisa.
        if (e.lista && ahora && (pendiente || (e.cuando == visto.cuando && e.tamano == visto.tamano)))
            return lanzar(e);
        e.cuando = visto.cuando;
        e.tamano = visto.tamano;
        return bajar(e);
    }
    const auto seguir = [this, servidorId, remota, visto] {
        std::string plantilla = std::filesystem::temp_directory_path() / "roxy-edicion-XXXXXX";
        if (!mkdtemp(plantilla.data())) { // 0700
            m_ventana.avisar("No se pudo crear una carpeta temporal en este equipo.");
            return;
        }
        auto e = std::make_unique<Edicion>();
        e->servidorId = servidorId;
        e->remota = remota;
        e->carpeta = plantilla;
        e->local = ruta::unir(plantilla, ruta::nombre(remota));
        e->cuando = visto.cuando;
        e->tamano = visto.tamano;
        e->espera.setSingleShot(true);
        e->espera.setInterval(400ms);
        e->espera.onTimeout = [this, e = e.get()] { comprobar(*e); };
        m_ediciones.push_back(std::move(e));
        bajar(*m_ediciones.back());
    };
    if (visto.tamano <= kGrande)
        seguir();
    else
        m_ventana.preguntar("¿Abrir «" + ruta::nombre(remota) + "»?",
                            "Pesa " + texto::tamano(visto.tamano) + " y antes hay que descargarlo a una carpeta temporal.",
                            "Abrir", seguir, false);
}

void EdicionController::bajar(Edicion& e)
{
    e.vigia.reset();
    e.espera.stop();
    e.lista = false;
    e.ocupada = true;
    TransferenciaDto t;
    t.sentido = Sentido::Bajada;
    t.servidorId = e.servidorId;
    t.servidor = servidor(e);
    t.origen = e.remota;
    t.destino = e.local;
    m_archivos.quitar(e.transferencia);
    e.transferencia = m_archivos.encolar(t);
}

void EdicionController::lanzar(const Edicion& e)
{
    m_abrir(e.local, [this](const std::string& error) {
        if (!error.empty())
            m_ventana.avisar(error);
    });
}

void EdicionController::acabo(const TransferenciaDto& t)
{
    const auto it = std::ranges::find_if(m_ediciones, [&](const auto& e) { return e->transferencia == t.id; });
    if (it == m_ediciones.end())
        return;
    Edicion& e = **it;
    const std::string nombre = "«" + ruta::nombre(e.remota) + "»";
    if (t.fase != FaseTransferencia::Lista) {
        e.ocupada = false;
        if (t.fase == FaseTransferencia::Fallida)
            m_ventana.avisar((t.sentido == Sentido::Subida ? "No se guardó " + nombre + " en el servidor: " : "") + t.error);
        return;
    }
    // La lista de transferencias no se llena con cada vez que se guarda.
    m_archivos.quitar(t.id);
    if (t.sentido == Sentido::Bajada) {
        e.ocupada = false;
        const auto m = marcar(e.local);
        if (!m) {
            m_ventana.avisar("No se pudo abrir la copia de " + nombre + ".");
            return;
        }
        e.guardada = *m;
        e.lista = true;
        e.vigia = cutefish::base::FileWatch::file(e.local, [&e] { e.espera.start(); });
        m_ventana.avisar(nombre + ": lo que guardes se subirá a «" + servidor(e) + "»");
        lanzar(e);
        return;
    }
    e.guardada = e.enviada;
    mirar(e, [this, &e, nombre](const std::string&, const std::optional<EntradaDto>& hay) {
        if (hay) {
            e.cuando = hay->cuando;
            e.tamano = hay->tamano;
        }
        e.ocupada = false;
        m_ventana.avisar(nombre + " guardado en «" + servidor(e) + "»");
        comprobar(e); // pudo cambiar otra vez mientras se subía
    });
}

void EdicionController::mirar(const Edicion& e, std::function<void(const std::string&, const std::optional<EntradaDto>&)> fin)
{
    m_archivos.remoto(e.servidorId).listar(ruta::padre(e.remota), [fin = std::move(fin), nombre = ruta::nombre(e.remota)](const ListadoDto& l) {
        const auto it = std::ranges::find(l.entradas, nombre, &EntradaDto::nombre);
        fin(l.error, it == l.entradas.end() ? std::nullopt : std::optional(*it));
    });
}

void EdicionController::comprobar(Edicion& e)
{
    const auto ahora = marcar(e.local);
    // Si está ocupada, se vuelve a mirar al acabar.
    if (!e.lista || e.ocupada || !ahora || *ahora == e.guardada)
        return;
    e.ocupada = true;
    mirar(e, [this, &e](const std::string& error, const std::optional<EntradaDto>& hay) {
        const std::string nombre = "«" + ruta::nombre(e.remota) + "»";
        if (!error.empty()) {
            e.ocupada = false;
            m_ventana.avisar("No se guardó " + nombre + " en el servidor: " + error + " Vuelve a guardarlo para intentarlo otra vez.");
            return;
        }
        if (hay && hay->cuando == e.cuando && hay->tamano == e.tamano)
            return subir(e);
        m_ventana.preguntar(hay ? nombre + " cambió en el servidor" : nombre + " ya no está en el servidor",
                            hay ? "Alguien lo modificó después de que lo abrieras. Si lo reemplazas, se perderán esos cambios."
                                : "¿Quieres volver a crearlo con lo que has guardado?",
                            hay ? "Reemplazar" : "Crear", [this, &e] { subir(e); }, hay.has_value(), [&e] { e.ocupada = false; });
    });
}

void EdicionController::subir(Edicion& e)
{
    const auto ahora = marcar(e.local);
    if (!ahora) { // a medio reemplazar: el aviso del cambio llegará después
        e.ocupada = false;
        return;
    }
    e.ocupada = true;
    e.enviada = *ahora;
    TransferenciaDto t;
    t.sentido = Sentido::Subida;
    t.servidorId = e.servidorId;
    t.servidor = servidor(e);
    t.origen = e.local;
    t.destino = e.remota;
    m_archivos.quitar(e.transferencia);
    e.transferencia = m_archivos.encolar(t);
}

std::vector<std::string> EdicionController::sinGuardar() const
{
    std::vector<std::string> r;
    for (const auto& e : m_ediciones) {
        const auto ahora = marcar(e->local);
        if (e->lista && ahora && *ahora != e->guardada)
            r.push_back(ruta::nombre(e->remota));
    }
    return r;
}
