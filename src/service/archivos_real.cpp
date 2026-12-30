#include "service/archivos_real.h"

#include <algorithm>
#include <deque>
#include <filesystem>

#include <libssh/server.h> // ssh_send_keepalive
#include <poll.h>
#include <sys/stat.h>

#include "base/event_loop.h"
#include "base/paths.h"
#include "base/thread_pool.h"
#include "service/cliente_sftp.h"
#include "util/texto.h"

using namespace std::chrono_literals;
namespace fs = std::filesystem;

struct ArchivosReal::Marcha
{
    std::atomic<bool> cancelada = false;
};

namespace {

constexpr auto kLatido = 30s;
constexpr auto kSinUso = 10min;
constexpr auto kEntreAvances = 100ms;

// Una operación para el hilo de un servidor.
struct Tarea
{
    std::function<void(ClienteSftp&)> hacer;
    // Si no se llegó a hacer: no se pudo conectar o se cayó. Desde el hilo.
    std::function<void(const std::string&)> fallar;
};

struct EnlaceSftp : Enlace
{
    std::deque<Tarea> rapidas; // listar, renombrar…: van antes
    std::deque<Tarea> transferencias;
    bool cerrado = false;   // el hilo ya no mira la cola
    bool despedido = false; // que acabe lo que tiene y cierre
};

ListadoDto listarLocal(const std::string& pedida)
{
    ListadoDto l;
    std::error_code e;
    l.carpeta = pedida.empty() ? cutefish::base::paths::home() : fs::path(pedida).lexically_normal().string();
    if (l.carpeta.size() > 1 && l.carpeta.ends_with('/'))
        l.carpeta.pop_back();
    for (fs::directory_iterator i(l.carpeta, e), fin; !e && i != fin; i.increment(e)) {
        EntradaDto n;
        n.nombre = i->path().filename();
        struct stat s {};
        if (lstat(i->path().c_str(), &s) != 0)
            continue; // se borró mientras se leía
        n.enlace = S_ISLNK(s.st_mode);
        if (struct stat destino {}; n.enlace && stat(i->path().c_str(), &destino) == 0)
            s = destino;
        n.carpeta = S_ISDIR(s.st_mode);
        n.tamano = uint64_t(s.st_size);
        n.modificado = texto::fecha(s.st_mtime);
        n.cuando = s.st_mtime;
        n.modo = s.st_mode & 07777;
        n.permisos = texto::permisos(n.modo);
        l.entradas.push_back(std::move(n));
    }
    if (e == std::errc::permission_denied)
        l.error = "No tienes permiso para abrir esta carpeta.";
    else if (e == std::errc::no_such_file_or_directory || e == std::errc::not_a_directory)
        l.error = "La carpeta no existe.";
    else if (e)
        l.error = "No se pudo leer la carpeta.";
    return l;
}

std::string explicar(const std::error_code& e)
{
    if (!e)
        return {};
    if (e == std::errc::permission_denied || e == std::errc::operation_not_permitted)
        return "No tienes permiso para hacer eso en esta carpeta.";
    if (e == std::errc::no_such_file_or_directory)
        return "Ya no existe.";
    if (e == std::errc::no_space_on_device)
        return "No queda espacio en este equipo.";
    if (e == std::errc::filename_too_long)
        return "El nombre es demasiado largo.";
    return "No se pudo hacer: " + e.message() + ".";
}

std::string permisosLocales(const std::string& r, uint32_t modo, bool dentro)
{
    const std::function<std::string(const std::string&, int)> cambiar = [&](const std::string& que, int nivel) -> std::string {
        struct stat s {};
        // Los enlaces de dentro no se siguen: llevarían fuera de la carpeta.
        if ((nivel == 0 ? stat(que.c_str(), &s) : lstat(que.c_str(), &s)) != 0)
            return explicar(std::error_code(errno, std::generic_category()));
        const bool carpeta = S_ISDIR(s.st_mode);
        if (nivel > 0 && !carpeta && !S_ISREG(s.st_mode))
            return {};
        const uint32_t especiales = s.st_mode & 07000;
        const auto poner = [&](uint32_t m) { return chmod(que.c_str(), especiales | m) == 0; };
        if (carpeta && dentro) {
            // Para poder entrar mientras tanto, aunque al final no se pueda.
            if ((s.st_mode & 0700) != 0700 && !poner(modo | 0700))
                return explicar(std::error_code(errno, std::generic_category()));
            std::error_code e;
            for (fs::directory_iterator i(que, e), fin; !e && i != fin; i.increment(e)) {
                if (const std::string error = cambiar(i->path(), nivel + 1); !error.empty())
                    return error;
            }
            if (e)
                return explicar(e);
        }
        if (!poner(nivel == 0 || carpeta ? modo : permisosDentro(modo, s.st_mode)))
            return explicar(std::error_code(errno, std::generic_category()));
        return {};
    };
    return cambiar(r, 0);
}

} // namespace

class ArchivosReal::Local : public SistemaArchivos
{
public:
    void listar(const std::string& carpeta, std::function<void(ListadoDto)> alLlegar) override
    {
        cutefish::base::runInThread([carpeta] { return listarLocal(carpeta); }, std::move(alLlegar)).detach();
    }
    void crearCarpeta(const std::string& r, AlTerminar fin) override
    {
        hacer(std::move(fin), [r] {
            std::error_code e;
            const bool nueva = fs::create_directory(r, e);
            return e ? explicar(e) : nueva ? "" : "Ya existe algo con ese nombre.";
        });
    }
    void renombrar(const std::string& de, const std::string& a, AlTerminar fin) override
    {
        hacer(std::move(fin), [de, a]() -> std::string {
            std::error_code e;
            if (de == a)
                return {};
            if (fs::symlink_status(a, e).type() != fs::file_type::not_found)
                return "Ya existe algo con ese nombre.";
            e.clear();
            fs::rename(de, a, e);
            return explicar(e);
        });
    }
    void eliminar(const std::string& r, AlTerminar fin) override
    {
        hacer(std::move(fin), [r] {
            std::error_code e;
            fs::remove_all(r, e); // de un enlace, solo el enlace
            return explicar(e);
        });
    }

    void cambiarPermisos(const std::string& r, uint32_t modo, bool dentro, AlTerminar fin) override
    {
        hacer(std::move(fin), [r, modo, dentro] { return permisosLocales(r, modo, dentro); });
    }

private:
    static void hacer(AlTerminar fin, std::function<std::string()> que)
    {
        cutefish::base::runInThread(std::move(que), std::move(fin)).detach();
    }
};

// Lo que hace el hilo de un servidor.
class ConexionSftp : public ConexionSsh
{
public:
    ConexionSftp(DatosConexion datos, std::shared_ptr<EnlaceSftp> enlace, cutefish::base::LoopHandle bucle,
                 std::weak_ptr<ArchivosReal*> receptor)
        : ConexionSsh(datos, enlace)
        , m_servidorId(datos.servidor.id)
        , m_e(std::move(enlace))
        , m_bucle(std::move(bucle))
        , m_receptor(std::move(receptor))
    {
        texto::olvidar(datos.contrasena);
        texto::olvidar(datos.privada);
    }

    void correr()
    {
        std::string error = "Conexión cancelada.";
        try {
            establecer();
            // Desde aquí, con bloqueo: para cancelar se corta el descriptor.
            const long espera = 60;
            ssh_options_set(sesion(), SSH_OPTIONS_TIMEOUT, &espera);
            ssh_set_blocking(sesion(), 1);
            {
                const std::lock_guard cerrojo(m_e->mutex);
                m_e->corte = ssh_get_fd(sesion());
            }
            if (m_e->cancelado)
                throw Cancelada {};
            ClienteSftp cliente(sesion());
            error = "Se perdió la conexión con el servidor.";
            atender(cliente);
        } catch (const Fallo& f) {
            error = f.mensaje;
        } catch (const Cancelada&) {
        } catch (const std::exception& e) {
            error = e.what();
        }
        std::deque<Tarea> quedan;
        {
            const std::lock_guard cerrojo(m_e->mutex);
            m_e->corte = -1;
            m_e->cerrado = true;
            quedan.swap(m_e->rapidas);
            for (Tarea& t : m_e->transferencias)
                quedan.push_back(std::move(t));
            m_e->transferencias.clear();
        }
        for (const Tarea& t : quedan)
            t.fallar(error);
    }

protected:
    void contar(const std::string&) override {}
    void pedirHuella(const HuellaDto& h) override
    {
        avisar([h, enlace = m_e](ArchivosReal& a) {
            if (a.alPedirHuella)
                a.alPedirHuella(h, [enlace](bool si) { enlace->responder(si ? std::optional<std::string>("") : std::nullopt); });
        });
    }
    void pedirSecreto(const std::string& pregunta) override
    {
        avisar([pregunta, enlace = m_e, id = m_servidorId](ArchivosReal& a) {
            if (a.alPedirSecreto)
                a.alPedirSecreto(id, pregunta, [enlace](std::optional<std::string> r) { enlace->responder(std::move(r)); });
        });
    }

private:
    void avisar(std::function<void(ArchivosReal&)> tarea)
    {
        m_bucle.post([receptor = m_receptor, tarea = std::move(tarea)] {
            if (const auto s = receptor.lock())
                tarea(**s);
        });
    }

    std::optional<Tarea> siguiente(bool soloRapidas)
    {
        const std::lock_guard cerrojo(m_e->mutex);
        for (auto* cola : {&m_e->rapidas, soloRapidas ? nullptr : &m_e->transferencias}) {
            if (cola && !cola->empty()) {
                Tarea t = std::move(cola->front());
                cola->pop_front();
                return t;
            }
        }
        // Dentro del cerrojo: nadie puede añadir algo entre medias.
        if (!soloRapidas && (m_e->despedido || Reloj::now() - m_usada > kSinUso))
            m_e->cerrado = true;
        return {};
    }

    void hacer(const Tarea& t, ClienteSftp& cliente)
    {
        try {
            t.hacer(cliente);
        } catch (const ErrorConexion& e) {
            t.fallar(m_e->cancelado ? "Conexión cancelada." : e.what());
            throw;
        }
        m_usada = Reloj::now();
    }

    void atender(ClienteSftp& cliente)
    {
        // Mientras dura una transferencia, las operaciones cortas se cuelan
        // entre sus trozos.
        colar = [this, &cliente] {
            while (const auto t = siguiente(true))
                hacer(*t, cliente);
        };
        esperan = [this] {
            const std::lock_guard cerrojo(m_e->mutex);
            return !m_e->rapidas.empty();
        };
        auto latido = Reloj::now() + kLatido;
        for (;;) {
            if (const auto t = siguiente(false)) {
                hacer(*t, cliente);
                continue;
            }
            if (m_e->cerrado)
                return;
            if (Reloj::now() >= latido) {
                ssh_send_keepalive(sesion());
                latido = Reloj::now() + kLatido;
            }
            esperar(ssh_get_fd(sesion()), POLLIN, latido - Reloj::now());
            if (!cliente.atender())
                return;
        }
    }

    int64_t m_servidorId;
    std::shared_ptr<EnlaceSftp> m_e;
    cutefish::base::LoopHandle m_bucle;
    std::weak_ptr<ArchivosReal*> m_receptor;
    Reloj::time_point m_usada = Reloj::now();

public:
    // Las del hilo que las llama; las usan las transferencias.
    static thread_local std::function<bool()> esperan;
    static thread_local std::function<void()> colar;
};

thread_local std::function<bool()> ConexionSftp::esperan;
thread_local std::function<void()> ConexionSftp::colar;

class ArchivosReal::Remoto : public SistemaArchivos
{
public:
    Remoto(ArchivosReal& servicio, int64_t id)
        : m_servicio(servicio)
        , m_id(id)
    {
    }
    ~Remoto() override
    {
        for (const auto& e : m_enlaces) {
            if (const auto vivo = e.lock())
                vivo->cancelar();
        }
    }

    void listar(const std::string& carpeta, std::function<void(ListadoDto)> alLlegar) override
    {
        const auto bucle = cutefish::base::EventLoop::current()->handle();
        const auto entregar = [bucle, alLlegar = std::move(alLlegar)](ListadoDto l) {
            bucle.post([alLlegar, l = std::move(l)] { alLlegar(l); });
        };
        const auto fallo = [entregar, carpeta](const std::string& e) { entregar({e, {}, carpeta}); };
        pedir({[entregar, fallo, carpeta](ClienteSftp& c) {
                   try {
                       entregar(c.listar(carpeta));
                   } catch (const ErrorArchivo& e) {
                       fallo(e.what());
                   }
               },
               fallo}, false);
    }
    void crearCarpeta(const std::string& r, AlTerminar fin) override
    {
        hacer(std::move(fin), [r](ClienteSftp& c) { c.crearCarpeta(r); });
    }
    void renombrar(const std::string& de, const std::string& a, AlTerminar fin) override
    {
        hacer(std::move(fin), [de, a](ClienteSftp& c) { c.renombrar(de, a); });
    }
    void eliminar(const std::string& r, AlTerminar fin) override
    {
        hacer(std::move(fin), [r](ClienteSftp& c) { c.eliminar(r); });
    }

    void cambiarPermisos(const std::string& r, uint32_t modo, bool dentro, AlTerminar fin) override
    {
        hacer(std::move(fin), [r, modo, dentro](ClienteSftp& c) { c.cambiarPermisos(r, modo, dentro); });
    }

    void pedir(Tarea tarea, bool transferencia)
    {
        const auto servidor = m_servicio.m_servidores.buscar(m_id);
        if (!servidor)
            return tarea.fallar("Ese servidor ya no está en la lista.");
        DatosConexion datos = DatosConexion::leer(*servidor, m_servicio.m_servidores, m_servicio.m_llaves);
        // Si se editó, la conexión de antes acaba lo suyo y esta va aparte.
        const std::string identidad = servidor->direccion() + "\n" + std::to_string(servidor->llaveId) + "\n" + datos.contrasena;
        if (m_enlace) {
            const std::lock_guard cerrojo(m_enlace->mutex);
            if (identidad != m_identidad) {
                m_enlace->despedido = true;
            } else if (!m_enlace->cerrado) {
                (transferencia ? m_enlace->transferencias : m_enlace->rapidas).push_back(std::move(tarea));
                m_enlace->despertar();
                return;
            }
        }
        if (m_enlace)
            m_enlace->despertar();
        m_identidad = identidad;
        m_enlace = std::make_shared<EnlaceSftp>();
        std::erase_if(m_enlaces, [](const auto& e) { return e.expired(); });
        m_enlaces.push_back(m_enlace);
        (transferencia ? m_enlace->transferencias : m_enlace->rapidas).push_back(std::move(tarea));
        auto conexion = std::make_shared<ConexionSftp>(std::move(datos), m_enlace,
                                                       cutefish::base::EventLoop::current()->handle(), m_servicio.m_yo);
        m_servicio.m_hilos.lanzar([conexion] { conexion->correr(); });
    }

private:
    void hacer(AlTerminar fin, std::function<void(ClienteSftp&)> que)
    {
        const auto bucle = cutefish::base::EventLoop::current()->handle();
        const auto acabar = [bucle, fin = std::move(fin)](const std::string& error) { bucle.post([fin, error] { fin(error); }); };
        pedir({[acabar, que = std::move(que)](ClienteSftp& c) {
                   try {
                       que(c);
                       acabar({});
                   } catch (const ErrorArchivo& e) {
                       acabar(e.what());
                   }
               },
               acabar}, false);
    }

    ArchivosReal& m_servicio;
    int64_t m_id;
    std::string m_identidad;
    std::shared_ptr<EnlaceSftp> m_enlace; // el actual
    std::vector<std::weak_ptr<EnlaceSftp>> m_enlaces;
};

ArchivosReal::ArchivosReal(ServidorDao& servidores, LlaveDao& llaves)
    : m_servidores(servidores)
    , m_llaves(llaves)
    , m_local(std::make_unique<Local>())
    , m_yo(std::make_shared<ArchivosReal*>(this))
{
}

ArchivosReal::~ArchivosReal()
{
    m_yo.reset();
    for (auto& [id, m] : m_marchas)
        m->cancelada = true;
    // Corta las conexiones; m_hilos espera después a que acaben.
    m_remotos.clear();
}

SistemaArchivos& ArchivosReal::local() { return *m_local; }

SistemaArchivos& ArchivosReal::remoto(int64_t id) { return servidor(id); }

ArchivosReal::Remoto& ArchivosReal::servidor(int64_t id)
{
    auto& r = m_remotos[id];
    if (!r)
        r = std::make_unique<Remoto>(*this, id);
    return *r;
}

void ArchivosReal::cambio(int64_t id, const std::function<void(TransferenciaDto&)>& que)
{
    const auto it = std::ranges::find(m_cola, id, &TransferenciaDto::id);
    if (it == m_cola.end())
        return;
    que(*it);
    const TransferenciaDto t = *it;
    if (alCambiar)
        alCambiar();
    if (t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa) {
        m_marchas.erase(id);
        // También si falló: puede haber llegado una parte de una carpeta.
        if (alCompletar)
            alCompletar(t);
    }
}

void ArchivosReal::instalarLlave(int64_t servidorId, const std::string& publica,
                                 std::function<void(const std::string&, bool)> fin)
{
    const auto bucle = cutefish::base::EventLoop::current()->handle();
    const auto acabar = [bucle, fin = std::move(fin)](const std::string& error, bool yaEstaba) {
        bucle.post([fin, error, yaEstaba] { fin(error, yaEstaba); });
    };
    servidor(servidorId).pedir({[acabar, publica](ClienteSftp& c) {
                                    try {
                                        acabar({}, !c.autorizar(publica));
                                    } catch (const ErrorArchivo& e) {
                                        acabar(e.what(), false);
                                    }
                                },
                                [acabar](const std::string& e) { acabar(e, false); }}, false);
}

int64_t ArchivosReal::encolar(TransferenciaDto t)
{
    t.id = m_siguiente++;
    m_cola.push_back(std::move(t));
    empezar(m_cola.back());
    return m_siguiente - 1;
}

void ArchivosReal::reintentar(int64_t id)
{
    const auto it = std::ranges::find(m_cola, id, &TransferenciaDto::id);
    // Cancelada pero sin acabar de pararse, todavía no.
    if (it != m_cola.end() && !m_marchas.contains(id)
        && (it->fase == FaseTransferencia::Fallida || it->fase == FaseTransferencia::Cancelada))
        empezar(*it);
}

void ArchivosReal::empezar(TransferenciaDto& t)
{
    t.fase = FaseTransferencia::EnCola;
    t.total = t.hechos = 0;
    t.error.clear();
    const auto marcha = m_marchas[t.id] = std::make_shared<Marcha>();
    const auto bucle = cutefish::base::EventLoop::current()->handle();
    const auto avisar = [bucle, yo = std::weak_ptr(m_yo), id = t.id, marcha](std::function<void(TransferenciaDto&)> que) {
        bucle.post([yo, id, marcha, que = std::move(que)] {
            const auto s = yo.lock();
            if (!s)
                return;
            const auto m = (*s)->m_marchas.find(id);
            if (m != (*s)->m_marchas.end() && m->second == marcha)
                (*s)->cambio(id, que);
        });
    };
    const auto acabar = [avisar, marcha](const std::string& error) {
        avisar([error, cancelada = marcha->cancelada.load()](TransferenciaDto& t) {
            t.fase = cancelada ? FaseTransferencia::Cancelada : error.empty() ? FaseTransferencia::Lista : FaseTransferencia::Fallida;
            t.error = error;
        });
    };
    const auto hacer = [avisar, acabar, marcha, sentido = t.sentido, de = t.origen, a = t.destino](ClienteSftp& c) {
        if (marcha->cancelada)
            return acabar({});
        avisar([](TransferenciaDto& t) { t.fase = FaseTransferencia::Activa; });
        uint64_t hechos = 0;
        auto ultimo = std::chrono::steady_clock::time_point {};
        const auto contar = [&](bool ya) {
            const auto ahora = std::chrono::steady_clock::now();
            if (!ya && ahora - ultimo < kEntreAvances)
                return;
            ultimo = ahora;
            avisar([hechos](TransferenciaDto& t) {
                t.hechos = hechos;
                t.total = std::max(t.total, hechos); // creció mientras se copiaba
            });
        };
        const ClienteSftp::Avance avance {
            [&](uint64_t total) { avisar([total](TransferenciaDto& t) { t.total = total; }); },
            [&](uint64_t mas) {
                hechos += mas;
                contar(false);
                if (marcha->cancelada)
                    throw TransferenciaCancelada {};
            },
            [&] { return ConexionSftp::esperan(); },
            [&] {
                if (marcha->cancelada)
                    throw TransferenciaCancelada {};
                ConexionSftp::colar();
            },
        };
        try {
            if (sentido == Sentido::Subida)
                c.subir(de, a, avance);
            else
                c.bajar(de, a, avance);
            contar(true);
            acabar({});
        } catch (const TransferenciaCancelada&) {
            acabar({});
        } catch (const ErrorArchivo& e) {
            acabar(e.what());
        }
    };
    const int64_t servidorId = t.servidorId;
    if (alCambiar)
        alCambiar();
    servidor(servidorId).pedir({hacer, acabar}, true);
}

void ArchivosReal::cancelar(int64_t id)
{
    if (const auto it = m_marchas.find(id); it != m_marchas.end())
        it->second->cancelada = true;
    // Una en cola no tiene que esperar a que le toque.
    const auto t = std::ranges::find(m_cola, id, &TransferenciaDto::id);
    if (t != m_cola.end() && t->fase == FaseTransferencia::EnCola)
        cambio(id, [](TransferenciaDto& t) { t.fase = FaseTransferencia::Cancelada; });
}

void ArchivosReal::limpiar()
{
    std::erase_if(m_cola, [](const TransferenciaDto& t) {
        return t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa;
    });
    if (alCambiar)
        alCambiar();
}

void ArchivosReal::quitar(int64_t id)
{
    std::erase_if(m_cola, [id](const TransferenciaDto& t) {
        return t.id == id && t.fase != FaseTransferencia::EnCola && t.fase != FaseTransferencia::Activa;
    });
    if (alCambiar)
        alCambiar();
}
