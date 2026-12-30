#include "service/conexion_ssh.h"

#include <algorithm>
#include <csignal>
#include <cstring>
#include <utility>

#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include "util/texto.h"

using namespace std::chrono_literals;

namespace {

constexpr auto kEsperaRed = 10s;  // por cada dirección del servidor
constexpr auto kEsperaPaso = 30s; // cifrado y autenticación

struct CierraLlave
{
    void operator()(ssh_key k) const { ssh_key_free(k); }
};
using LlaveSsh = std::unique_ptr<std::remove_pointer_t<ssh_key>, CierraLlave>;

struct Descriptor
{
    int n = -1;
    ~Descriptor() { cerrar(); }
    Descriptor() = default;
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor& operator=(int otro)
    {
        cerrar();
        n = otro;
        return *this;
    }
    int soltar() { return std::exchange(n, -1); }
    void cerrar()
    {
        if (n >= 0)
            close(n);
        n = -1;
    }
};

} // namespace

Enlace::Enlace()
    : aviso(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK))
{
}

Enlace::~Enlace() { close(aviso); }

void Enlace::despertar() const { eventfd_write(aviso, 1); }

void Enlace::cancelar()
{
    cancelado = true;
    {
        const std::lock_guard cerrojo(mutex);
        if (corte >= 0)
            shutdown(corte, SHUT_RDWR);
    }
    despertar();
}

void Enlace::responder(std::optional<std::string> valor)
{
    {
        const std::lock_guard cerrojo(mutex);
        respuesta = std::move(valor);
        respondida = true;
    }
    despertar();
}

DatosConexion DatosConexion::leer(const ServidorDto& servidor, ServidorDao& servidores, LlaveDao& llaves)
{
    DatosConexion d {servidor, servidores.contrasena(servidor.id), {}, false};
    if (servidor.autenticacion == Autenticacion::Llave) {
        if (const auto l = llaves.buscar(servidor.llaveId)) {
            d.privada = llaves.privada(l->id);
            d.conFrase = l->conFrase;
        }
    }
    return d;
}

void ConexionSsh::CierraSesion::operator()(ssh_session s) const
{
    // Un descriptor que no creó, libssh solo lo cierra en algunos errores,
    // y entonces ya no lo da. Si lo da, sigue abierto y es nuestro.
    const int fd = ssh_get_fd(s);
    ssh_disconnect(s);
    if (fd >= 0)
        close(fd);
    ssh_free(s);
}

ConexionSsh::ConexionSsh(DatosConexion datos, std::shared_ptr<Enlace> enlace)
    : m_d(std::move(datos))
    , m_e(std::move(enlace))
{
}

ConexionSsh::~ConexionSsh()
{
    texto::olvidar(m_d.contrasena);
    texto::olvidar(m_d.privada);
}

void ConexionSsh::establecer()
{
    cifrar(abrirRed());
    identificar();
    entrar();
}

void ConexionSsh::esperar(int fd, short eventos, Reloj::duration maximo)
{
    pollfd p[2] = {{m_e->aviso, POLLIN, 0}, {fd, eventos, 0}};
    const auto ms = std::chrono::ceil<std::chrono::milliseconds>(maximo).count();
    poll(p, fd >= 0 ? 2 : 1, int(std::max<int64_t>(0, ms)));
    eventfd_t n;
    eventfd_read(m_e->aviso, &n);
    if (m_e->cancelado)
        throw Cancelada {};
}

short ConexionSsh::escrituraPendiente() const
{
    return ssh_get_poll_flags(m_s.get()) & SSH_WRITE_PENDING ? POLLOUT : 0;
}

int ConexionSsh::paso(const std::function<int()>& llamada, int otraVez)
{
    const auto limite = Reloj::now() + kEsperaPaso;
    for (;;) {
        const int r = llamada();
        if (r != otraVez)
            return r;
        const auto queda = limite - Reloj::now();
        if (queda <= 0s)
            throw Fallo {"El servidor tarda demasiado en responder."};
        esperar(ssh_get_fd(m_s.get()), POLLIN | escrituraPendiente(), std::min<Reloj::duration>(queda, 1s));
    }
}

// El usuario puede tardar lo que quiera.
std::optional<std::string> ConexionSsh::respuesta(const std::function<void()>& preguntar)
{
    {
        const std::lock_guard cerrojo(m_e->mutex);
        m_e->respondida = false;
    }
    preguntar();
    for (;;) {
        {
            const std::lock_guard cerrojo(m_e->mutex);
            if (m_e->respondida)
                return std::exchange(m_e->respuesta, {});
        }
        esperar(-1, 0, 60s);
    }
}

std::string ConexionSsh::secreto(const std::string& pregunta)
{
    auto r = respuesta([&] { pedirSecreto(pregunta); });
    if (!r)
        throw Fallo {"Conexión cancelada."};
    contar("Iniciando sesión…");
    return std::move(*r);
}

int ConexionSsh::abrirRed()
{
    const ServidorDto& s = m_d.servidor;
    addrinfo pistas {};
    pistas.ai_socktype = SOCK_STREAM;
    pistas.ai_flags = AI_ADDRCONFIG;
    addrinfo* lista = nullptr;
    // Lo único que no se puede interrumpir; por eso va en su hilo.
    const int e = getaddrinfo(s.host.c_str(), std::to_string(s.puerto).c_str(), &pistas, &lista);
    const std::unique_ptr<addrinfo, decltype(&freeaddrinfo)> direcciones(e == 0 ? lista : nullptr, freeaddrinfo);
    if (m_e->cancelado)
        throw Cancelada {};
    if (!direcciones)
        throw Fallo {"No se encontró «" + s.host + "». Revisa el nombre y tu conexión."};

    Descriptor red;
    int error = 0;
    for (const addrinfo* a = lista; a; a = a->ai_next) {
        red = socket(a->ai_family, a->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC, a->ai_protocol);
        if (red.n < 0) {
            error = errno;
            continue;
        }
        error = connect(red.n, a->ai_addr, a->ai_addrlen) == 0 ? 0 : errno;
        if (error == EINPROGRESS) {
            const auto limite = Reloj::now() + kEsperaRed;
            pollfd p {red.n, POLLOUT, 0};
            while (poll(&p, 1, 0) == 0 && Reloj::now() < limite)
                esperar(red.n, POLLOUT, limite - Reloj::now());
            socklen_t n = sizeof error;
            if (p.revents == 0)
                error = ETIMEDOUT;
            else
                getsockopt(red.n, SOL_SOCKET, SO_ERROR, &error, &n);
        }
        if (error == 0)
            break;
    }
    const std::string puerto = std::to_string(s.puerto);
    if (error == ECONNREFUSED)
        throw Fallo {"El servidor rechazó la conexión en el puerto " + puerto + ". Comprueba que el puerto sea ese y que SSH esté activo."};
    if (error == ETIMEDOUT)
        throw Fallo {"El servidor no responde. Revisa la dirección, el puerto y tu conexión."};
    if (error == ENETUNREACH || error == EHOSTUNREACH)
        throw Fallo {"No hay forma de llegar al servidor. Revisa la dirección y tu conexión."};
    if (error != 0)
        throw Fallo {std::string("No se pudo conectar: ") + std::strerror(error) + "."};

    // Las teclas, sin esperar a juntar más; y si la red se cae, enterarse.
    const int si = 1;
    const unsigned caida = 60'000;
    setsockopt(red.n, IPPROTO_TCP, TCP_NODELAY, &si, sizeof si);
    setsockopt(red.n, IPPROTO_TCP, TCP_USER_TIMEOUT, &caida, sizeof caida);
    return red.soltar();
}

void ConexionSsh::cifrar(int fd)
{
    Descriptor red;
    red = fd;
    const ServidorDto& s = m_d.servidor;
    m_s.reset(ssh_new());
    if (!m_s)
        throw Fallo {"No hay memoria para la conexión."};
    // Solo cuenta lo que se ve en la aplicación, no ~/.ssh/config.
    const bool no = false;
    const unsigned puerto = unsigned(s.puerto);
    ssh_options_set(m_s.get(), SSH_OPTIONS_PROCESS_CONFIG, &no);
    ssh_options_set(m_s.get(), SSH_OPTIONS_HOST, s.host.c_str());
    ssh_options_set(m_s.get(), SSH_OPTIONS_PORT, &puerto);
    ssh_options_set(m_s.get(), SSH_OPTIONS_USER, s.usuario.c_str());
    if (ssh_options_set(m_s.get(), SSH_OPTIONS_FD, &fd) != SSH_OK)
        throw Fallo {"No se pudo preparar la conexión."};
    red.soltar(); // desde aquí lo cierra CierraSesion
    ssh_set_blocking(m_s.get(), 0);
    contar("Cifrando la conexión…");
    if (paso([&] { return ssh_connect(m_s.get()); }) != SSH_OK)
        throw Fallo {std::string("No se pudo establecer una conexión segura: ") + ssh_get_error(m_s.get())};
}

// Antes de mandar ninguna contraseña, saber a quién.
void ConexionSsh::identificar()
{
    ssh_key k = nullptr;
    if (ssh_get_server_publickey(m_s.get(), &k) != SSH_OK)
        throw Fallo {"El servidor no mostró su identidad."};
    const LlaveSsh llave(k);
    unsigned char* resumen = nullptr;
    size_t n = 0;
    if (ssh_get_publickey_hash(k, SSH_PUBLICKEY_HASH_SHA256, &resumen, &n) != 0)
        throw Fallo {"No se pudo leer la identidad del servidor."};
    char* huella = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, resumen, n);
    ssh_clean_pubkey_hash(&resumen);
    if (!huella)
        throw Fallo {"No se pudo leer la identidad del servidor."};
    HuellaDto h {m_d.servidor.host, m_d.servidor.puerto, {}, huella, texto::hoy()};
    ssh_string_free_char(huella);
    switch (ssh_key_type(k)) {
    case SSH_KEYTYPE_ED25519: h.tipo = "Ed25519"; break;
    case SSH_KEYTYPE_RSA: h.tipo = "RSA"; break;
    case SSH_KEYTYPE_ECDSA_P256:
    case SSH_KEYTYPE_ECDSA_P384:
    case SSH_KEYTYPE_ECDSA_P521: h.tipo = "ECDSA"; break;
    default: h.tipo = ssh_key_type_to_char(ssh_key_type(k)); break;
    }
    contar("Comprobando la identidad del servidor…");
    if (!respuesta([&] { pedirHuella(h); }))
        throw Fallo {"Conexión cancelada: no se aceptó la identidad del servidor."};
}

void ConexionSsh::entrar()
{
    contar("Iniciando sesión…");
    ssh_session s = m_s.get();
    int r = paso([&] { return ssh_userauth_none(s, nullptr); }, SSH_AUTH_AGAIN);
    // Un servidor puede pedir varias cosas seguidas: llave y código, por ejemplo.
    for (int vuelta = 0; r != SSH_AUTH_SUCCESS; ++vuelta) {
        if (r == SSH_AUTH_ERROR)
            throw Fallo {std::string("Falló el inicio de sesión: ") + ssh_get_error(s)};
        if (vuelta > 0 && r != SSH_AUTH_PARTIAL)
            throw Fallo {m_d.servidor.autenticacion == Autenticacion::Llave
                             ? "El servidor no aceptó la llave. Comprueba el usuario y que la llave pública esté en el servidor."
                             : "El usuario o la contraseña no son correctos."};
        if (vuelta == 4)
            throw Fallo {"El servidor pide demasiados pasos para entrar."};
        const int admite = ssh_userauth_list(s, nullptr);
        const bool llave = m_d.servidor.autenticacion == Autenticacion::Llave;
        if (llave && vuelta == 0) {
            if (!(admite & SSH_AUTH_METHOD_PUBLICKEY))
                throw Fallo {"El servidor no admite entrar con llave."};
            r = conLlave();
        } else if (admite & SSH_AUTH_METHOD_PASSWORD) {
            r = conContrasena();
        } else if (admite & SSH_AUTH_METHOD_INTERACTIVE) {
            r = conPreguntas();
        } else {
            throw Fallo {"El servidor no admite entrar con contraseña. Usa una llave."};
        }
    }
}

int ConexionSsh::conLlave()
{
    if (m_d.privada.empty())
        throw Fallo {"La llave de este servidor ya no existe. Edítalo y elige otra."};
    std::string frase;
    if (m_d.conFrase)
        frase = secreto("Frase de paso de la llave");
    ssh_key k = nullptr;
    // Sin frase, que falle en vez de pedirla por la consola.
    const auto sinConsola = [](const char*, char*, size_t, int, int, void*) { return -1; };
    const int e = ssh_pki_import_privkey_base64(m_d.privada.c_str(), m_d.conFrase ? frase.c_str() : nullptr,
                                                sinConsola, nullptr, &k);
    texto::olvidar(frase);
    if (e != SSH_OK)
        throw Fallo {m_d.conFrase ? "La frase de paso no es correcta." : "No se pudo leer la llave."};
    const LlaveSsh llave(k);
    return paso([&] { return ssh_userauth_publickey(m_s.get(), nullptr, k); }, SSH_AUTH_AGAIN);
}

int ConexionSsh::conContrasena()
{
    std::string clave = std::exchange(m_d.contrasena, {});
    if (clave.empty())
        clave = secreto("Contraseña");
    const int r = paso([&] { return ssh_userauth_password(m_s.get(), nullptr, clave.c_str()); }, SSH_AUTH_AGAIN);
    texto::olvidar(clave);
    return r;
}

// Lo que pregunte el servidor: la contraseña, un código…
int ConexionSsh::conPreguntas()
{
    ssh_session s = m_s.get();
    const auto llamada = [&] { return ssh_userauth_kbdint(s, nullptr, nullptr); };
    int r = paso(llamada, SSH_AUTH_AGAIN);
    while (r == SSH_AUTH_INFO) {
        const int n = ssh_userauth_kbdint_getnprompts(s);
        for (int i = 0; i < n; ++i) {
            char visible = 0;
            const char* p = ssh_userauth_kbdint_getprompt(s, unsigned(i), &visible);
            std::string pregunta = texto::recortar(p ? p : "");
            // La guardada solo contesta a lo que parece una contraseña.
            const bool clave = !visible && (texto::contiene(pregunta, "password") || texto::contiene(pregunta, "contraseña"));
            std::string r1 = clave ? std::exchange(m_d.contrasena, {}) : std::string();
            if (r1.empty())
                r1 = secreto(pregunta.empty() ? "Respuesta" : pregunta);
            ssh_userauth_kbdint_setanswer(s, unsigned(i), r1.c_str());
            texto::olvidar(r1);
        }
        r = paso(llamada, SSH_AUTH_AGAIN);
    }
    return r;
}

Hilos::Hilos()
{
    // Escribir en una conexión que se acaba de caer no debe cerrar la aplicación.
    std::signal(SIGPIPE, SIG_IGN);
}

Hilos::~Hilos()
{
    for (Hilo& h : m_hilos)
        h.hilo.join();
}

void Hilos::lanzar(std::function<void()> trabajo)
{
    std::erase_if(m_hilos, [](Hilo& h) {
        if (!*h.acabado)
            return false;
        h.hilo.join();
        return true;
    });
    auto acabado = std::make_shared<std::atomic<bool>>(false);
    m_hilos.push_back({std::thread([trabajo = std::move(trabajo), acabado] {
                           trabajo();
                           *acabado = true;
                       }),
                       acabado});
}
