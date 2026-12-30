#include "service/cliente_sftp.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <deque>
#include <filesystem>
#include <random>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "service/archivos_service.h"
#include "util/texto.h"

namespace fs = std::filesystem;

namespace {

// Cuánto pedir sin esperar respuesta: lo que la línea mueve en unas décimas.
// Así se llena aunque haya latencia, y ni cancelar ni listar otra carpeta
// tienen que esperar mucho a lo que ya está en camino.
class Ventana
{
public:
    size_t bytes() const { return m_bytes; }
    void llego(size_t n)
    {
        m_contados += n;
        const std::chrono::duration<double> pasado = Reloj::now() - m_desde;
        if (pasado.count() < 0.1)
            return;
        m_bytes = size_t(std::clamp(double(m_contados) / pasado.count() * 0.3, 256.0 * 1024, 4096.0 * 1024));
        m_contados = 0;
        m_desde = Reloj::now();
    }

private:
    using Reloj = std::chrono::steady_clock;
    size_t m_bytes = 512 * 1024;
    size_t m_contados = 0;
    Reloj::time_point m_desde = Reloj::now();
};

constexpr size_t kMaxTrozo = 128 * 1024;
constexpr int kMaxProfundidad = 200;

struct Descriptor
{
    int n = -1;
    explicit Descriptor(int fd) : n(fd) {}
    ~Descriptor() { cerrar(); }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    bool cerrar() { return n < 0 || close(std::exchange(n, -1)) == 0; }
};

// Lo que hay que deshacer si algo no acaba.
struct AlSalir
{
    std::function<void()> f;
    ~AlSalir() { if (f) f(); }
};

std::string nombreParcial()
{
    std::random_device azar;
    return ".roxy-" + std::to_string(azar()) + std::to_string(azar() % 1000) + ".parcial";
}

// Un servidor malicioso podría dar nombres que se salgan de la carpeta.
bool nombreSeguro(const std::string& n)
{
    return !n.empty() && n != "." && n != ".." && n.find('/') == std::string::npos && n.find('\0') == std::string::npos;
}

[[noreturn]] void fallarLocal(const std::string& r)
{
    const int e = errno;
    const std::string n = "«" + ruta::nombre(r) + "»: ";
    switch (e) {
    case EACCES:
    case EPERM: throw ErrorArchivo(n + "no tienes permiso en este equipo.");
    case ENOSPC:
    case EDQUOT: throw ErrorArchivo(n + "no queda espacio en este equipo.");
    case ENOENT: throw ErrorArchivo(n + "ya no existe en este equipo.");
    case EROFS: throw ErrorArchivo(n + "esa carpeta es de solo lectura.");
    case EISDIR: throw ErrorArchivo(n + "en el destino hay una carpeta con ese nombre.");
    default: throw ErrorArchivo(n + std::strerror(e) + ".");
    }
}

} // namespace

ClienteSftp::ClienteSftp(ssh_session sesion)
    : m_s(sesion)
{
    m_sftp = sftp_new(m_s);
    if (!m_sftp || sftp_init(m_sftp) != SSH_OK) {
        const bool viva = ssh_is_connected(m_s);
        if (m_sftp)
            sftp_free(m_sftp);
        throw ErrorConexion(viva ? "El servidor no ofrece archivos por SFTP, o este usuario no puede usarlo."
                                 : "Se perdió la conexión con el servidor.");
    }
    if (sftp_limits_t l = sftp_limits(m_sftp)) {
        if (l->max_read_length > 0)
            m_lectura = size_t(std::min<uint64_t>(l->max_read_length, kMaxTrozo));
        if (l->max_write_length > 0)
            m_escritura = size_t(std::min<uint64_t>(l->max_write_length, kMaxTrozo));
        sftp_limits_free(l);
    }
}

ClienteSftp::~ClienteSftp() { sftp_free(m_sftp); }

bool ClienteSftp::atender()
{
    const int n = ssh_channel_poll_timeout(m_sftp->channel, 0, 0);
    return n >= 0 && ssh_is_connected(m_s) && !ssh_channel_is_closed(m_sftp->channel);
}

void ClienteSftp::fallar(const std::string& que) const
{
    const int e = sftp_get_error(m_sftp);
    if (!ssh_is_connected(m_s) || ssh_channel_is_eof(m_sftp->channel) || ssh_channel_is_closed(m_sftp->channel)
        || e == SSH_FX_NO_CONNECTION || e == SSH_FX_CONNECTION_LOST || ssh_get_error_code(m_s) == SSH_FATAL)
        throw ErrorConexion("Se perdió la conexión con el servidor.");
    const std::string n = que.empty() ? "" : "«" + (que == "/" ? que : ruta::nombre(que)) + "»: ";
    switch (e) {
    case SSH_FX_NO_SUCH_FILE:
    case SSH_FX_NO_SUCH_PATH: throw ErrorArchivo(n + "no existe en el servidor.");
    case SSH_FX_PERMISSION_DENIED:
    case SSH_FX_WRITE_PROTECT: throw ErrorArchivo(n + "el servidor no te da permiso.");
    case SSH_FX_FILE_ALREADY_EXISTS: throw ErrorArchivo(n + "ya existe algo con ese nombre.");
    case SSH_FX_OP_UNSUPPORTED: throw ErrorArchivo(n + "el servidor no admite esa operación.");
    default: throw ErrorArchivo(n + "el servidor no pudo hacerlo. Puede que falte espacio o permiso.");
    }
}

ClienteSftp::Atributos ClienteSftp::mirar(const std::string& r, bool seguirEnlaces)
{
    Atributos a(seguirEnlaces ? sftp_stat(m_sftp, r.c_str()) : sftp_lstat(m_sftp, r.c_str()));
    if (!a) {
        const int e = sftp_get_error(m_sftp);
        if (e != SSH_FX_NO_SUCH_FILE && e != SSH_FX_NO_SUCH_PATH)
            fallar(r);
    }
    return a;
}

std::string ClienteSftp::completa(const std::string& r)
{
    char* c = sftp_canonicalize_path(m_sftp, r.c_str());
    if (!c)
        fallar(r);
    const std::string s = c;
    ssh_string_free_char(c);
    return s;
}

std::vector<ClienteSftp::Atributos> ClienteSftp::leerCarpeta(const std::string& r)
{
    std::vector<Atributos> todo;
    const std::unique_ptr<std::remove_pointer_t<sftp_dir>, int (*)(sftp_dir)> d(sftp_opendir(m_sftp, r.c_str()), sftp_closedir);
    if (!d)
        fallar(r);
    while (sftp_attributes a = sftp_readdir(m_sftp, d.get())) {
        Atributos mia(a);
        if (a->name && nombreSeguro(a->name))
            todo.push_back(std::move(mia));
    }
    if (!sftp_dir_eof(d.get()))
        fallar(r);
    return todo;
}

ListadoDto ClienteSftp::listar(const std::string& pedida)
{
    ListadoDto l;
    l.carpeta = pedida.empty() ? completa(".") : pedida;
    // Una ruta escrita a mano puede traer «..» o una barra al final.
    if (l.carpeta != "/" && (l.carpeta.find("/.") != std::string::npos || l.carpeta.ends_with('/')))
        l.carpeta = completa(l.carpeta);
    for (const Atributos& a : leerCarpeta(l.carpeta)) {
        EntradaDto e;
        e.nombre = a->name;
        e.enlace = a->type == SSH_FILEXFER_TYPE_SYMLINK;
        e.carpeta = a->type == SSH_FILEXFER_TYPE_DIRECTORY;
        e.tamano = a->size;
        e.cuando = a->mtime;
        e.modo = a->permissions & 07777;
        if (e.enlace) {
            // Uno roto sigue siendo una entrada de la carpeta.
            const Atributos destino(sftp_stat(m_sftp, ruta::unir(l.carpeta, e.nombre).c_str()));
            if (destino) {
                e.carpeta = destino->type == SSH_FILEXFER_TYPE_DIRECTORY;
                e.tamano = destino->size;
                e.cuando = destino->mtime;
                e.modo = destino->permissions & 07777;
            }
        }
        if (e.cuando <= 2 * 86400) // hay equipos que no saben la fecha
            e.cuando = 0;
        e.modificado = e.cuando ? texto::fecha(e.cuando) : "";
        e.permisos = texto::permisos(e.modo);
        l.entradas.push_back(std::move(e));
    }
    return l;
}

void ClienteSftp::crearCarpeta(const std::string& r)
{
    if (mirar(r, false))
        throw ErrorArchivo("Ya existe algo con ese nombre.");
    if (sftp_mkdir(m_sftp, r.c_str(), 0777) != SSH_OK) // el servidor le quita lo suyo
        fallar(r);
}

void ClienteSftp::renombrar(const std::string& de, const std::string& a)
{
    if (de == a)
        return;
    // El servidor podría reemplazarlo sin avisar.
    if (mirar(a, false))
        throw ErrorArchivo("Ya existe algo con ese nombre.");
    if (sftp_rename(m_sftp, de.c_str(), a.c_str()) != SSH_OK)
        fallar(de);
}

void ClienteSftp::eliminar(const std::string& r)
{
    const std::function<void(const std::string&, bool, int)> quitar = [&](const std::string& que, bool carpeta, int nivel) {
        if (!carpeta) {
            if (sftp_unlink(m_sftp, que.c_str()) != SSH_OK)
                fallar(que);
            return;
        }
        if (nivel > kMaxProfundidad)
            throw ErrorArchivo("Hay demasiadas carpetas unas dentro de otras.");
        for (const Atributos& a : leerCarpeta(que))
            quitar(ruta::unir(que, a->name), a->type == SSH_FILEXFER_TYPE_DIRECTORY, nivel + 1);
        if (sftp_rmdir(m_sftp, que.c_str()) != SSH_OK)
            fallar(que);
    };
    const Atributos a = mirar(r, false);
    if (!a)
        throw ErrorArchivo("«" + ruta::nombre(r) + "»: no existe en el servidor.");
    quitar(r, a->type == SSH_FILEXFER_TYPE_DIRECTORY, 0);
}

void ClienteSftp::cambiarPermisos(const std::string& r, uint32_t modo, bool dentro)
{
    const std::function<void(const std::string&, bool, uint32_t, int)> cambiar = [&](const std::string& que, bool carpeta, uint32_t antes, int nivel) {
        const auto poner = [&](uint32_t m) {
            if (sftp_chmod(m_sftp, que.c_str(), (antes & 07000) | m) != SSH_OK)
                fallar(que);
        };
        if (nivel > kMaxProfundidad)
            throw ErrorArchivo("Hay demasiadas carpetas unas dentro de otras.");
        if (carpeta && dentro) {
            // Para poder entrar mientras tanto, aunque al final no se pueda.
            if ((antes & 0700) != 0700)
                poner(modo | 0700);
            // Los enlaces no se siguen: llevarían fuera de la carpeta.
            for (const Atributos& a : leerCarpeta(que)) {
                const bool otra = a->type == SSH_FILEXFER_TYPE_DIRECTORY;
                if (otra || a->type == SSH_FILEXFER_TYPE_REGULAR)
                    cambiar(ruta::unir(que, a->name), otra, a->permissions, nivel + 1);
            }
        }
        poner(nivel == 0 || carpeta ? modo : permisosDentro(modo, antes));
    };
    const Atributos a = mirar(r, true);
    if (!a)
        throw ErrorArchivo("«" + ruta::nombre(r) + "»: no existe en el servidor.");
    cambiar(r, a->type == SSH_FILEXFER_TYPE_DIRECTORY, a->permissions, 0);
}

bool ClienteSftp::autorizar(const std::string& publica)
{
    const std::string casa = completa(".");
    // Los equipos que no son Unix, como un router, guardan las llaves a su manera.
    if (casa == "/")
        throw ErrorArchivo("Este equipo no guarda las llaves en un archivo. Copia la llave pública y añádela con sus propias órdenes.");
    const std::string carpeta = ruta::unir(casa, ".ssh"), archivo = ruta::unir(carpeta, "authorized_keys");
    if (!mirar(carpeta, true) && sftp_mkdir(m_sftp, carpeta.c_str(), 0700) != SSH_OK)
        fallar(carpeta);
    std::string hay;
    if (const Atributos a = mirar(archivo, true)) {
        if (a->type != SSH_FILEXFER_TYPE_REGULAR || a->size > 1024 * 1024)
            throw ErrorArchivo("El archivo de llaves del servidor no es normal. No se ha tocado.");
        const Archivo f(sftp_open(m_sftp, archivo.c_str(), O_RDONLY, 0));
        if (!f)
            fallar(archivo);
        char b[16 * 1024];
        ssize_t n;
        while ((n = sftp_read(f.get(), b, sizeof b)) > 0)
            hay.append(b, size_t(n));
        if (n < 0)
            fallar(archivo);
    }
    // El comentario del final puede ser otro.
    const std::string sin = publica.substr(0, publica.find(' ', publica.find(' ') + 1));
    for (size_t i = 0, fin; i < hay.size(); i = fin + 1) {
        fin = std::min(hay.find('\n', i), hay.size());
        const std::string linea = hay.substr(i, fin - i);
        if (!linea.starts_with('#') && linea.find(sin) != std::string::npos)
            return false;
    }
    Archivo f(sftp_open(m_sftp, archivo.c_str(), O_WRONLY | O_CREAT | O_APPEND, 0600));
    if (!f)
        fallar(archivo);
    const std::string nueva = (hay.empty() || hay.ends_with('\n') ? "" : "\n") + publica + "\n";
    if (sftp_write(f.get(), nueva.data(), nueva.size()) != ssize_t(nueva.size()) || sftp_close(f.release()) != SSH_OK)
        fallar(archivo);
    return true;
}

void ClienteSftp::subir(const std::string& local, const std::string& remoto, const Avance& avance)
{
    std::vector<Paso> pasos;
    uint64_t total = 0;
    int raros = 0;
    // Los enlaces a archivos se copian como archivos; los enlaces a carpetas
    // de dentro no se siguen, que podrían dar vueltas.
    const std::function<void(const std::string&, const std::string&, int)> juntar = [&](const std::string& de, const std::string& a, int nivel) {
        struct stat s {}, propio {};
        if (lstat(de.c_str(), &propio) != 0 || stat(de.c_str(), &s) != 0)
            fallarLocal(de);
        if (S_ISREG(s.st_mode)) {
            pasos.push_back({de, a, s.st_mode, uint64_t(s.st_size), false});
            total += uint64_t(s.st_size);
        } else if (S_ISDIR(s.st_mode) && (nivel == 0 || !S_ISLNK(propio.st_mode)) && nivel < kMaxProfundidad) {
            pasos.push_back({de, a, s.st_mode, 0, true});
            std::error_code e;
            for (fs::directory_iterator i(de, e), fin; !e && i != fin; i.increment(e)) {
                const std::string n = i->path().filename();
                struct stat roto {};
                if (lstat(i->path().c_str(), &roto) == 0 && S_ISLNK(roto.st_mode) && stat(i->path().c_str(), &roto) != 0) {
                    ++raros;
                    continue;
                }
                juntar(ruta::unir(de, n), ruta::unir(a, n), nivel + 1);
            }
            if (e) {
                errno = e.value();
                fallarLocal(de);
            }
        } else {
            ++raros;
        }
        avance.pausa();
    };
    juntar(local, remoto, 0);
    avance.total(total);
    for (const Paso& p : pasos) {
        if (!p.carpeta) {
            subirArchivo(p, avance);
        } else if (const Atributos hay = mirar(p.a, true); !hay) {
            if (sftp_mkdir(m_sftp, p.a.c_str(), (p.modo & 0777) | 0700) != SSH_OK)
                fallar(p.a);
        } else if (hay->type != SSH_FILEXFER_TYPE_DIRECTORY) {
            throw ErrorArchivo("«" + ruta::nombre(p.a) + "»: en el destino hay un archivo con ese nombre.");
        }
        avance.hecho(0);
    }
    if (raros > 0)
        throw ErrorArchivo("Copiado, salvo " + std::to_string(raros) + " enlaces o archivos especiales.");
}

void ClienteSftp::subirArchivo(const Paso& p, const Avance& avance)
{
    Descriptor de(open(p.de.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (de.n < 0)
        fallarLocal(p.de);
    std::string destino = p.a;
    const Atributos viejo = mirar(p.a, true);
    if (viejo) {
        if (viejo->type == SSH_FILEXFER_TYPE_DIRECTORY)
            throw ErrorArchivo("«" + ruta::nombre(p.a) + "»: en el destino hay una carpeta con ese nombre.");
        destino = completa(p.a); // si es un enlace, se cambia a donde lleva
    }

    // A un nombre provisional, y al acabar se cambia por el definitivo.
    std::string parcial = ruta::unir(ruta::padre(destino), nombreParcial());
    Archivo a(sftp_open(m_sftp, parcial.c_str(), O_WRONLY | O_CREAT | O_EXCL, viejo ? 0600 : p.modo & 0777));
    AlSalir limpiar;
    if (a)
        limpiar.f = [&] {
            a.reset();
            if (ssh_is_connected(m_s))
                sftp_unlink(m_sftp, parcial.c_str());
        };
    if (a && viejo) {
        // El reemplazo conserva dueño y permisos; si no se puede, se escribe
        // en el mismo archivo.
        const Atributos nuevo(sftp_fstat(a.get()));
        const bool mismoDueno = nuevo && nuevo->uid == viejo->uid && nuevo->gid == viejo->gid;
        if ((!mismoDueno && sftp_chown(m_sftp, parcial.c_str(), viejo->uid, viejo->gid) != SSH_OK)
            || sftp_chmod(m_sftp, parcial.c_str(), viejo->permissions & 07777) != SSH_OK) {
            std::exchange(limpiar.f, {})();
        }
    }
    const bool enSitio = !a;
    if (enSitio) {
        if (!viejo)
            fallar(p.a);
        a.reset(sftp_open(m_sftp, destino.c_str(), O_WRONLY | O_TRUNC, 0));
        if (!a)
            fallar(p.a);
    }

    struct Pedido
    {
        sftp_aio aio;
        size_t n;
    };
    std::deque<Pedido> vuelo;
    // Lo que quede en camino hay que recogerlo, o libssh lo guarda para siempre.
    const AlSalir recoger {[&] {
        for (Pedido& v : vuelo) {
            if (ssh_is_connected(m_s))
                sftp_aio_wait_write(&v.aio);
            sftp_aio_free(v.aio);
        }
    }};
    std::vector<char> trozo(m_escritura);
    Ventana ventana;
    size_t pendiente = 0;
    uint64_t enviados = 0;
    bool fin = false;
    while (!fin || !vuelo.empty()) {
        const bool parar = avance.esperan();
        while (!fin && !parar && pendiente < ventana.bytes()) {
            const ssize_t n = read(de.n, trozo.data(), trozo.size());
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0)
                fallarLocal(p.de);
            if (n == 0) {
                fin = true;
                break;
            }
            for (size_t hecho = 0; hecho < size_t(n);) {
                sftp_aio aio = nullptr;
                const ssize_t e = sftp_aio_begin_write(a.get(), trozo.data() + hecho, size_t(n) - hecho, &aio);
                if (e <= 0)
                    fallar(p.a);
                vuelo.push_back({aio, size_t(e)});
                hecho += size_t(e);
                pendiente += size_t(e);
            }
        }
        if (vuelo.empty()) {
            avance.pausa();
            continue;
        }
        Pedido v = vuelo.front();
        vuelo.pop_front();
        const ssize_t e = sftp_aio_wait_write(&v.aio);
        sftp_aio_free(v.aio);
        if (e != ssize_t(v.n))
            fallar(p.a);
        pendiente -= v.n;
        ventana.llego(v.n);
        enviados += v.n;
        avance.hecho(v.n);
    }
    if (const Atributos f(sftp_fstat(a.get())); f && f->flags & SSH_FILEXFER_ATTR_SIZE && f->size != enviados)
        throw ErrorArchivo("«" + ruta::nombre(p.a) + "»: no llegó completo al servidor.");
    if (sftp_close(a.release()) != SSH_OK)
        fallar(p.a);
    if (enSitio)
        return;
    if (sftp_rename(m_sftp, parcial.c_str(), destino.c_str()) != SSH_OK) {
        // Sin la extensión de OpenSSH, no reemplaza lo que ya existe.
        if (!viejo || sftp_unlink(m_sftp, destino.c_str()) != SSH_OK
            || sftp_rename(m_sftp, parcial.c_str(), destino.c_str()) != SSH_OK)
            fallar(p.a);
    }
    limpiar.f = {};
}

void ClienteSftp::bajar(const std::string& remoto, const std::string& local, const Avance& avance)
{
    std::vector<Paso> pasos;
    uint64_t total = 0;
    int raros = 0;
    const std::function<void(const std::string&, const std::string&, Atributos, int)> juntar =
        [&](const std::string& de, const std::string& a, Atributos s, int nivel) {
            if (s->type == SSH_FILEXFER_TYPE_SYMLINK) {
                s = mirar(de, true);
                if (!s || (s->type == SSH_FILEXFER_TYPE_DIRECTORY && nivel > 0)) {
                    ++raros;
                    return;
                }
            }
            if (s->type == SSH_FILEXFER_TYPE_REGULAR) {
                pasos.push_back({de, a, s->permissions, s->size, false});
                total += s->size;
            } else if (s->type == SSH_FILEXFER_TYPE_DIRECTORY && nivel < kMaxProfundidad) {
                pasos.push_back({de, a, s->permissions, 0, true});
                for (Atributos& hijo : leerCarpeta(de)) {
                    const std::string n = hijo->name;
                    juntar(ruta::unir(de, n), ruta::unir(a, n), std::move(hijo), nivel + 1);
                }
            } else {
                ++raros;
            }
            avance.pausa();
        };
    Atributos s = mirar(remoto, false);
    if (!s)
        throw ErrorArchivo("«" + ruta::nombre(remoto) + "»: no existe en el servidor.");
    juntar(remoto, local, std::move(s), 0);
    avance.total(total);
    for (const Paso& p : pasos) {
        struct stat hay {};
        if (!p.carpeta) {
            bajarArchivo(p, avance);
        } else if (mkdir(p.a.c_str(), (p.modo & 0777) | 0700) != 0
                   && (errno != EEXIST || stat(p.a.c_str(), &hay) != 0 || !S_ISDIR(hay.st_mode))) {
            if (errno == EEXIST || S_ISREG(hay.st_mode))
                throw ErrorArchivo("«" + ruta::nombre(p.a) + "»: en el destino hay un archivo con ese nombre.");
            fallarLocal(p.a);
        }
        avance.hecho(0);
    }
    if (raros > 0)
        throw ErrorArchivo("Copiado, salvo " + std::to_string(raros) + " enlaces o archivos especiales.");
}

void ClienteSftp::bajarArchivo(const Paso& p, const Avance& avance)
{
    const Archivo de(sftp_open(m_sftp, p.de.c_str(), O_RDONLY, 0));
    if (!de)
        fallar(p.de);
    std::string destino = p.a;
    struct stat viejo {};
    const bool habia = stat(destino.c_str(), &viejo) == 0;
    if (habia) {
        if (S_ISDIR(viejo.st_mode)) {
            errno = EISDIR;
            fallarLocal(destino);
        }
        std::error_code e;
        const fs::path real = fs::canonical(destino, e);
        if (!e)
            destino = real;
    }
    const std::string parcial = ruta::unir(ruta::padre(destino), nombreParcial());
    Descriptor a(open(parcial.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW,
                      habia ? 0600 : (p.modo & 0777) | 0600));
    if (a.n < 0)
        fallarLocal(p.a);
    AlSalir limpiar {[&] { unlink(parcial.c_str()); }};
    if (habia)
        fchmod(a.n, viejo.st_mode & 07777);

    const auto escribir = [&](const char* b, size_t n, uint64_t donde) {
        while (n > 0) {
            const ssize_t e = pwrite(a.n, b, n, off_t(donde));
            if (e < 0 && errno == EINTR)
                continue;
            if (e < 0)
                fallarLocal(p.a);
            b += e;
            n -= size_t(e);
            donde += uint64_t(e);
        }
    };
    struct Pedido
    {
        sftp_aio aio;
        uint64_t donde;
        size_t n;
    };
    std::deque<Pedido> vuelo, huecos;
    std::vector<char> trozo(m_lectura);
    const AlSalir recoger {[&] {
        for (Pedido& v : vuelo) {
            if (ssh_is_connected(m_s))
                sftp_aio_wait_read(&v.aio, trozo.data(), trozo.size());
            sftp_aio_free(v.aio);
        }
    }};
    Ventana ventana;
    uint64_t siguiente = 0, recibidos = 0;
    bool fin = false;
    while (!fin || !vuelo.empty() || !huecos.empty()) {
        // Más allá del tamaño anunciado se tantea de uno en uno: puede haber
        // crecido, o ser de los que dicen medir 0.
        const bool parar = avance.esperan();
        while (!fin && !parar && huecos.empty() && (vuelo.empty() || (siguiente < p.tamano && vuelo.size() * m_lectura < ventana.bytes()))) {
            sftp_aio aio = nullptr;
            const uint64_t queda = siguiente < p.tamano ? p.tamano - siguiente : m_lectura;
            const ssize_t e = sftp_aio_begin_read(de.get(), size_t(std::min<uint64_t>(queda, m_lectura)), &aio);
            if (e <= 0)
                fallar(p.de);
            vuelo.push_back({aio, siguiente, size_t(e)});
            siguiente += uint64_t(e);
        }
        if (vuelo.empty()) {
            avance.pausa();
            // El servidor puede dar menos de lo pedido: lo que faltó se pide
            // aparte, cuando no queda nada en camino.
            if (!huecos.empty()) {
                Pedido& h = huecos.front();
                sftp_seek64(de.get(), h.donde);
                const ssize_t mas = sftp_read(de.get(), trozo.data(), std::min(h.n, trozo.size()));
                if (mas < 0)
                    fallar(p.de);
                escribir(trozo.data(), size_t(mas), h.donde);
                recibidos += uint64_t(mas);
                avance.hecho(uint64_t(mas));
                h.donde += uint64_t(mas);
                h.n -= size_t(mas);
                if (mas == 0 || h.n == 0)
                    huecos.pop_front();
                sftp_seek64(de.get(), siguiente);
            }
            continue;
        }
        Pedido v = vuelo.front();
        vuelo.pop_front();
        ssize_t n = sftp_aio_wait_read(&v.aio, trozo.data(), trozo.size());
        sftp_aio_free(v.aio);
        if (n < 0)
            fallar(p.de);
        if (n == 0) {
            fin = true;
            continue;
        }
        if (fin) // el archivo cambió mientras se copiaba
            throw ErrorArchivo("«" + ruta::nombre(p.de) + "»: cambió mientras se descargaba. Inténtalo otra vez.");
        ventana.llego(size_t(n));
        escribir(trozo.data(), size_t(n), v.donde);
        recibidos += uint64_t(n);
        avance.hecho(uint64_t(n));
        if (size_t(n) < v.n)
            huecos.push_back({nullptr, v.donde + uint64_t(n), v.n - size_t(n)});
    }
    if (recibidos < p.tamano)
        throw ErrorArchivo("«" + ruta::nombre(p.de) + "»: no llegó completo. Inténtalo otra vez.");
    if (!a.cerrar() || rename(parcial.c_str(), destino.c_str()) != 0)
        fallarLocal(p.a);
    limpiar.f = {};
}
