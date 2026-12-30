#include "service/ssh_real.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include <libssh/server.h> // ssh_send_keepalive
#include <poll.h>

#include "base/event_loop.h"
#include "service/sesion_base.h"

using namespace std::chrono_literals;

namespace {

constexpr auto kLatido = 30s;
// Lo que puede esperar a que la interfaz lo dibuje antes de dejar de leer.
constexpr size_t kMaxPendiente = 512 * 1024;

struct EnlaceTerminal : Enlace
{
    std::string haciaServidor;
    std::string haciaInterfaz;
    bool interfazAvisada = false;
    int columnas = 80;
    int filas = 24;
    bool cambioTamano = false;
};

} // namespace

class SesionReal : public SesionBase
{
public:
    SesionReal(SshReal& servicio, ServidorDto servidor)
        : m_servicio(servicio)
        , m_servidor(std::move(servidor))
    {
    }
    ~SesionReal() override { cortar(); }

    void conectar() override;
    void redimensionar(int columnas, int filas) override;

protected:
    void enviar(const std::string& bytes) override;

private:
    friend class ConexionTerminal;
    void cortar();
    void recibir();
    void preguntarHuella(const HuellaDto& huella);
    void preguntarSecreto(const std::string& pregunta);
    void terminar(FaseSesion fase, const std::string& mensaje);

    SshReal& m_servicio;
    ServidorDto m_servidor;
    std::shared_ptr<EnlaceTerminal> m_enlace;
    // Uno por conexión: lo que llegue tarde de la anterior se descarta.
    std::shared_ptr<SesionReal*> m_yo;
};

// Lo que hace el hilo de una terminal.
class ConexionTerminal : public ConexionSsh
{
public:
    ConexionTerminal(DatosConexion datos, std::shared_ptr<EnlaceTerminal> enlace, cutefish::base::LoopHandle bucle,
                     std::weak_ptr<SesionReal*> receptor)
        : ConexionSsh(std::move(datos), enlace)
        , m_e(std::move(enlace))
        , m_bucle(std::move(bucle))
        , m_receptor(std::move(receptor))
    {
    }

    void correr()
    {
        try {
            establecer();
            abrirTerminal();
            avisar([](SesionReal& s) {
                s.reiniciar();
                s.estado(FaseSesion::Conectada, {});
                s.avisar();
            });
            m_dentro = true;
            conversar();
            terminar(FaseSesion::Desconectada, "La sesión terminó.");
        } catch (const Fallo& f) {
            terminar(m_dentro ? FaseSesion::Desconectada : FaseSesion::Error, f.mensaje);
        } catch (const Cancelada&) {
            // Quien canceló ya no espera respuesta.
        }
    }

protected:
    void contar(const std::string& mensaje) override
    {
        avisar([mensaje](SesionReal& s) { s.estado(FaseSesion::Conectando, mensaje); });
    }
    void pedirHuella(const HuellaDto& h) override
    {
        avisar([h](SesionReal& s) { s.preguntarHuella(h); });
    }
    void pedirSecreto(const std::string& pregunta) override
    {
        avisar([pregunta](SesionReal& s) { s.preguntarSecreto(pregunta); });
    }

private:
    void avisar(std::function<void(SesionReal&)> tarea)
    {
        m_bucle.post([receptor = m_receptor, tarea = std::move(tarea)] {
            if (const auto s = receptor.lock())
                tarea(**s);
        });
    }
    void terminar(FaseSesion fase, const std::string& mensaje)
    {
        avisar([fase, mensaje](SesionReal& s) { s.terminar(fase, mensaje); });
    }

    void abrirTerminal()
    {
        ssh_session s = sesion();
        m_canal = ssh_channel_new(s); // lo libera ssh_free()
        const auto [columnas, filas] = tamano();
        if (!m_canal || paso([&] { return ssh_channel_open_session(m_canal); }) != SSH_OK
            || paso([&] { return ssh_channel_request_pty_size(m_canal, "xterm-256color", columnas, filas); }) != SSH_OK)
            throw Fallo {std::string("El servidor no abrió una terminal: ") + ssh_get_error(s)};
        // Para que los acentos se vean bien. Si no la admite, no pasa nada.
        if (const char* idioma = std::getenv("LANG"); idioma && *idioma)
            paso([&] { return ssh_channel_request_env(m_canal, "LANG", idioma); });
        if (paso([&] { return ssh_channel_request_shell(m_canal); }) != SSH_OK)
            throw Fallo {std::string("El servidor no abrió una terminal: ") + ssh_get_error(s)};
    }

    std::pair<int, int> tamano()
    {
        const std::lock_guard cerrojo(m_e->mutex);
        m_e->cambioTamano = false;
        return {m_e->columnas, m_e->filas};
    }

    void conversar()
    {
        ssh_session s = sesion();
        std::string salida;
        auto latido = Reloj::now() + kLatido;
        std::vector<char> trozo(32 * 1024);
        for (;;) {
            bool cambio, lleno;
            {
                const std::lock_guard cerrojo(m_e->mutex);
                salida += std::exchange(m_e->haciaServidor, {});
                cambio = m_e->cambioTamano;
                lleno = m_e->haciaInterfaz.size() >= kMaxPendiente;
            }
            if (cambio) {
                const auto [columnas, filas] = tamano();
                ssh_channel_change_pty_size(m_canal, columnas, filas);
            }

            // Primero leer: también atiende lo demás del protocolo, como el
            // permiso para seguir escribiendo.
            bool hubo = false;
            while (!lleno) {
                const int n = ssh_channel_read_nonblocking(m_canal, trozo.data(), uint32_t(trozo.size()), 0);
                if (n > 0) {
                    lleno = entregar({trozo.data(), size_t(n)});
                    hubo = true;
                    continue;
                }
                if (ssh_channel_is_eof(m_canal))
                    return;
                if (n == SSH_ERROR || !ssh_is_connected(s))
                    throw Fallo {"Se perdió la conexión con el servidor."};
                if (ssh_channel_is_closed(m_canal))
                    return;
                break;
            }
            if (!salida.empty()) {
                const int n = ssh_channel_write(m_canal, salida.data(), uint32_t(std::min<size_t>(salida.size(), 32 * 1024)));
                if (n == SSH_ERROR)
                    throw Fallo {"Se perdió la conexión con el servidor."};
                if (n > 0) {
                    salida.erase(0, size_t(n));
                    // Si queda algo y se pudo escribir, seguir sin dormir.
                    if (!salida.empty())
                        continue;
                }
            }
            if (Reloj::now() >= latido) {
                ssh_send_keepalive(s);
                latido = Reloj::now() + kLatido;
            }
            if (hubo && !lleno)
                continue;
            esperar(ssh_get_fd(s), short((lleno ? 0 : POLLIN) | escrituraPendiente()), latido - Reloj::now());
        }
    }

    // Un solo aviso para todo lo que se junte mientras la interfaz dibuja.
    bool entregar(std::string_view bytes)
    {
        bool avisada, lleno;
        {
            const std::lock_guard cerrojo(m_e->mutex);
            m_e->haciaInterfaz += bytes;
            lleno = m_e->haciaInterfaz.size() >= kMaxPendiente;
            avisada = std::exchange(m_e->interfazAvisada, true);
        }
        if (!avisada)
            avisar([](SesionReal& s) { s.recibir(); });
        return lleno;
    }

    std::shared_ptr<EnlaceTerminal> m_e;
    cutefish::base::LoopHandle m_bucle;
    std::weak_ptr<SesionReal*> m_receptor;
    ssh_channel m_canal = nullptr;
    bool m_dentro = false;
};

void SesionReal::conectar()
{
    cortar();
    // Pudo editarse desde que se abrió la pestaña.
    if (const auto s = m_servicio.m_servidores.buscar(m_servidor.id))
        m_servidor = *s;
    m_enlace = std::make_shared<EnlaceTerminal>();
    m_enlace->columnas = m_emulador.columnas();
    m_enlace->filas = m_emulador.filas();
    m_yo = std::make_shared<SesionReal*>(this);
    estado(FaseSesion::Conectando, "Conectando con " + m_servidor.host + "…");
    auto conexion = std::make_shared<ConexionTerminal>(
        DatosConexion::leer(m_servidor, m_servicio.m_servidores, m_servicio.m_llaves), m_enlace,
        cutefish::base::EventLoop::current()->handle(), m_yo);
    m_servicio.m_hilos.lanzar([conexion] { conexion->correr(); });
}

void SesionReal::cortar()
{
    m_yo.reset();
    if (!m_enlace)
        return;
    m_enlace->cancelar();
    m_enlace.reset();
}

void SesionReal::enviar(const std::string& bytes)
{
    if (!m_enlace)
        return;
    {
        const std::lock_guard cerrojo(m_enlace->mutex);
        m_enlace->haciaServidor += bytes;
    }
    m_enlace->despertar();
}

void SesionReal::redimensionar(int columnas, int filas)
{
    SesionBase::redimensionar(columnas, filas);
    if (!m_enlace)
        return;
    {
        const std::lock_guard cerrojo(m_enlace->mutex);
        m_enlace->columnas = m_emulador.columnas();
        m_enlace->filas = m_emulador.filas();
        m_enlace->cambioTamano = true;
    }
    m_enlace->despertar();
}

void SesionReal::recibir()
{
    std::string bytes;
    {
        const std::lock_guard cerrojo(m_enlace->mutex);
        bytes.swap(m_enlace->haciaInterfaz);
        m_enlace->interfazAvisada = false;
    }
    if (bytes.size() >= kMaxPendiente)
        m_enlace->despertar();
    m_emulador.recibir(bytes);
    avisar();
}

void SesionReal::preguntarHuella(const HuellaDto& huella)
{
    // Con el enlace de esta conexión: si se corta, la respuesta no llega a la siguiente.
    if (alPedirHuella)
        alPedirHuella(huella, [enlace = m_enlace](bool si) {
            enlace->responder(si ? std::optional<std::string>("") : std::nullopt);
        });
}

void SesionReal::preguntarSecreto(const std::string& pregunta)
{
    if (alPedirSecreto)
        alPedirSecreto(pregunta, [enlace = m_enlace](std::optional<std::string> r) {
            enlace->responder(std::move(r));
        });
}

void SesionReal::terminar(FaseSesion fase, const std::string& mensaje)
{
    cortar();
    apagar();
    // Lo último: quien escucha puede destruir la sesión.
    estado(fase, mensaje);
}

SshReal::SshReal(ServidorDao& servidores, LlaveDao& llaves)
    : m_servidores(servidores)
    , m_llaves(llaves)
{
}

std::unique_ptr<Sesion> SshReal::crear(const ServidorDto& servidor)
{
    return std::make_unique<SesionReal>(*this, servidor);
}
