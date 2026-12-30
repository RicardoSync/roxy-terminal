#include "service/archivos_demo.h"

#include <algorithm>
#include <chrono>
#include <ctime>

#include "util/texto.h"

using namespace std::chrono_literals;

class ArchivosDemo::Arbol : public SistemaArchivos
{
public:
    explicit Arbol(std::string inicio)
        : m_inicio(std::move(inicio))
    {
        for (std::string r = m_inicio; r != "/"; r = ruta::padre(r))
            carpeta(r);
    }
    void carpeta(const std::string& r) { m_todo[r] = {ruta::nombre(r), true, 0, "12 dic 2026", "rwxr-xr-x", false, 1797100000, 0755}; }
    void archivo(const std::string& r, uint64_t tamano, uint32_t modo = 0644)
    {
        m_todo[r] = {ruta::nombre(r), false, tamano, "18 dic 2026", texto::permisos(modo), false, 1797620000, modo};
    }

    void listar(const std::string& pedida, std::function<void(ListadoDto)> alLlegar) override
    {
        const std::string donde = pedida.empty() ? m_inicio : pedida;
        ListadoDto l;
        l.carpeta = donde;
        const auto it = m_todo.find(donde);
        if (donde != "/" && (it == m_todo.end() || !it->second.carpeta))
            l.error = "La carpeta no existe.";
        else if (donde == "/root")
            l.error = "No tienes permiso para abrir esta carpeta.";
        else
            for (const auto& [r, e] : m_todo) {
                if (ruta::padre(r) == donde)
                    l.entradas.push_back(e);
            }
        luego([alLlegar = std::move(alLlegar), l = std::move(l)] { alLlegar(l); });
    }
    void crearCarpeta(const std::string& r, AlTerminar fin) override
    {
        const bool existe = m_todo.contains(r);
        if (!existe) {
            carpeta(r);
            m_todo[r].modificado = texto::hoy();
            m_todo[r].cuando = std::time(nullptr);
        }
        responder(fin, existe ? "Ya existe algo con ese nombre." : "");
    }
    void renombrar(const std::string& de, const std::string& a, AlTerminar fin) override
    {
        if (de == a || m_todo.contains(a)) {
            responder(fin, de == a ? "" : "Ya existe algo con ese nombre.");
            return;
        }
        const auto rama = ramaDe(de);
        quitar(de);
        pegar(rama, a);
        responder(fin, "");
    }
    void eliminar(const std::string& r, AlTerminar fin) override
    {
        quitar(r);
        responder(fin, "");
    }

    void cambiarPermisos(const std::string& r, uint32_t modo, bool dentro, AlTerminar fin) override
    {
        for (auto& [clave, e] : m_todo) {
            if (clave != r && !(dentro && clave.starts_with(r + "/")))
                continue;
            e.modo = clave == r || e.carpeta ? modo : permisosDentro(modo, e.modo);
            e.permisos = texto::permisos(e.modo);
        }
        responder(fin, "");
    }

    // Lo que cuelga de una ruta, con las claves relativas a ella.
    std::map<std::string, EntradaDto> ramaDe(const std::string& r) const
    {
        std::map<std::string, EntradaDto> rama;
        for (const auto& [clave, e] : m_todo) {
            if (clave == r || clave.starts_with(r + "/"))
                rama[clave.substr(r.size())] = e;
        }
        return rama;
    }
    void pegar(const std::map<std::string, EntradaDto>& rama, const std::string& donde)
    {
        for (const auto& [relativa, e] : rama) {
            EntradaDto& n = m_todo[donde + relativa] = e;
            n.nombre = ruta::nombre(donde + relativa);
        }
    }

private:
    static void responder(const AlTerminar& fin, const std::string& error)
    {
        luego([fin, error] { fin(error); });
    }
    void quitar(const std::string& r)
    {
        std::erase_if(m_todo, [&](const auto& par) { return par.first == r || par.first.starts_with(r + "/"); });
    }

    std::string m_inicio;
    std::map<std::string, EntradaDto> m_todo;
};

ArchivosDemo::ArchivosDemo()
    : m_local(std::make_unique<Arbol>("/home/demo"))
{
    Arbol& a = *m_local;
    a.carpeta("/home/demo/Descargas");
    a.archivo("/home/demo/Descargas/debian-13.iso", 790'000'000);
    a.carpeta("/home/demo/Documentos");
    a.archivo("/home/demo/Documentos/contrato.pdf", 482'000);
    a.archivo("/home/demo/Documentos/presupuesto.ods", 38'400);
    a.carpeta("/home/demo/sitio-web");
    a.archivo("/home/demo/sitio-web/index.html", 5'200);
    a.archivo("/home/demo/sitio-web/estilos.css", 12'800);
    a.archivo("/home/demo/logo.svg", 3'100);
    a.archivo("/home/demo/notas.txt", 860);
    m_reloj.setInterval(100ms);
    m_reloj.onTimeout = [this] { avanzar(); };
}

ArchivosDemo::~ArchivosDemo() = default;

SistemaArchivos& ArchivosDemo::local() { return *m_local; }

SistemaArchivos& ArchivosDemo::remoto(int64_t servidorId)
{
    auto& a = m_remotos[servidorId];
    if (!a) {
        a = std::make_unique<Arbol>("/home/usuario");
        a->carpeta("/etc");
        a->archivo("/etc/hosts", 220);
        a->carpeta("/root");
        a->carpeta("/var");
        a->carpeta("/var/log");
        a->archivo("/var/log/syslog", 2'400'000, 0640);
        a->carpeta("/home/usuario/respaldos");
        a->archivo("/home/usuario/respaldos/base-2026-12-28.sql.gz", 148'000'000);
        a->carpeta("/home/usuario/www");
        a->archivo("/home/usuario/www/index.html", 5'100);
        a->archivo("/home/usuario/desplegar.sh", 1'900, 0755);
        a->archivo("/home/usuario/notas.txt", 640);
        a->archivo("/home/usuario/.bashrc", 3'500);
        a->carpeta("/home/usuario/.ssh");
    }
    return *a;
}

void ArchivosDemo::instalarLlave(int64_t, const std::string&, std::function<void(const std::string&, bool)> fin)
{
    luego([fin = std::move(fin)] { fin({}, false); });
}

int64_t ArchivosDemo::encolar(TransferenciaDto t)
{
    remoto(t.servidorId);
    const Arbol& de = t.sentido == Sentido::Subida ? *m_local : *m_remotos.at(t.servidorId);
    t.id = m_siguiente++;
    t.fase = FaseTransferencia::EnCola;
    t.total = 0;
    for (const auto& [r, e] : de.ramaDe(t.origen))
        t.total += e.tamano;
    m_cola.push_back(std::move(t));
    if (!m_reloj.isActive())
        m_reloj.start();
    if (alCambiar)
        alCambiar();
    return m_siguiente - 1;
}

void ArchivosDemo::cancelar(int64_t id)
{
    for (TransferenciaDto& t : m_cola) {
        if (t.id == id && (t.fase == FaseTransferencia::EnCola || t.fase == FaseTransferencia::Activa))
            t.fase = FaseTransferencia::Cancelada;
    }
    if (alCambiar)
        alCambiar();
}

void ArchivosDemo::reintentar(int64_t id)
{
    for (TransferenciaDto& t : m_cola) {
        if (t.id == id && (t.fase == FaseTransferencia::Fallida || t.fase == FaseTransferencia::Cancelada)) {
            t.fase = FaseTransferencia::EnCola;
            t.hechos = 0;
        }
    }
    m_reloj.start();
}

void ArchivosDemo::limpiar()
{
    std::erase_if(m_cola, [](const TransferenciaDto& t) {
        return t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa;
    });
    if (alCambiar)
        alCambiar();
}

void ArchivosDemo::quitar(int64_t id)
{
    std::erase_if(m_cola, [id](const TransferenciaDto& t) {
        return t.id == id && t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa;
    });
    if (alCambiar)
        alCambiar();
}

void ArchivosDemo::avanzar()
{
    // Dos a la vez, y cada una tarda unos tres segundos.
    int activas = 0;
    std::vector<TransferenciaDto> acabadas;
    for (TransferenciaDto& t : m_cola) {
        if ((t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa) || ++activas > 2)
            continue;
        t.fase = FaseTransferencia::Activa;
        t.hechos = std::min(t.total, t.hechos + t.total / 30 + 1);
        if (t.hechos < t.total)
            continue;
        t.fase = FaseTransferencia::Lista;
        Arbol& otro = *m_remotos.at(t.servidorId);
        Arbol& de = t.sentido == Sentido::Subida ? *m_local : otro;
        Arbol& a = t.sentido == Sentido::Subida ? otro : *m_local;
        a.pegar(de.ramaDe(t.origen), t.destino);
        acabadas.push_back(t);
    }
    if (activas == 0)
        m_reloj.stop();
    if (alCambiar)
        alCambiar();
    for (const TransferenciaDto& t : acabadas) {
        if (alCompletar)
            alCompletar(t);
    }
}
