// Conexiones de verdad contra servidor_prueba, en esta misma máquina. Cada
// grupo es independiente, para poder lanzarlos a la vez:
//
//   pruebas_ssh SERVIDOR_PRUEBA llaves|terminal|caudal|entrar|cortes|sftp|copias|edicion
//
// Los grupos sftp, copias y edicion necesitan el sftp-server de OpenSSH; sin él, se saltan.
#include <chrono>
#include <cstdio>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <random>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "controller/edicion_controller.h"
#include "dao/memoria_dao.h"
#include "service/archivos_real.h"
#include "service/llave_real.h"
#include "service/ssh_real.h"
#include "ui/application.h"
#include "ui/test_driver.h"
#include "util/texto.h"

using namespace cutefish;

namespace {

int fallos = 0;

void comprobar(bool bien, const std::string& que)
{
    std::printf("%s %s\n", bien ? "  bien " : "  FALLA", que.c_str());
    fallos += !bien;
}

bool espera(const std::function<bool()>& c, int s = 12) { return ui::TestDriver::waitFor(c, std::chrono::seconds(s)); }

struct Servidor
{
    pid_t pid = -1;
    int entrada = -1;
    int puerto = 0;
    Servidor(const char* programa, const std::string& clave, const std::string& publica, const char* modo)
    {
        int a[2], b[2];
        if (pipe2(a, O_CLOEXEC) || pipe2(b, O_CLOEXEC))
            return;
        pid = fork();
        if (pid == 0) {
            dup2(a[0], 0);
            dup2(b[1], 1);
            execl(programa, programa, clave.c_str(), publica.c_str(), modo, nullptr);
            _exit(1);
        }
        close(a[0]);
        close(b[1]);
        entrada = a[1];
        FILE* f = fdopen(b[0], "r");
        if (std::fscanf(f, "%d", &puerto) != 1)
            puerto = 0;
        std::fclose(f);
    }
    ~Servidor()
    {
        close(entrada);
        waitpid(pid, nullptr, 0);
    }
};

// Una sesión con sus avisos apuntados.
struct Prueba
{
    std::unique_ptr<Sesion> sesion;
    EstadoSesionDto estado;
    PantallaDto pantalla;
    HuellaDto huella;
    int preguntas = 0;
    std::string pregunta;
    bool aceptar = true;
    std::optional<std::string> secreto;

    Prueba(SshService& ssh, const ServidorDto& s)
        : sesion(ssh.crear(s))
    {
        sesion->alCambiarEstado = [this](const EstadoSesionDto& e) { estado = e; };
        sesion->alCambiarPantalla = [this](const PantallaDto& p) { pantalla = p; };
        sesion->alPedirHuella = [this](const HuellaDto& h, std::function<void(bool)> r) { huella = h; r(aceptar); };
        sesion->alPedirSecreto = [this](const std::string& p, std::function<void(std::optional<std::string>)> r) {
            ++preguntas;
            pregunta = p;
            r(secreto);
        };
        sesion->redimensionar(90, 20);
        sesion->conectar();
    }
    std::string texto() const { return sesion->leer({pantalla.primera, 0}, {pantalla.primera + pantalla.filas, 0}); }
    bool dice(const std::string& que, int s = 12) { return espera([&] { return texto().find(que) != std::string::npos; }, s); }
    bool entra() { return espera([&] { return estado.fase != FaseSesion::Conectando; }) && estado.fase == FaseSesion::Conectada; }
    bool falla(const std::string& con)
    {
        const bool si = espera([&] { return estado.fase == FaseSesion::Error; }) && estado.mensaje.find(con) != std::string::npos;
        if (!si)
            std::printf("    (%s)\n", estado.mensaje.c_str());
        return si;
    }
    void orden(const std::string& o) { sesion->escribir(o); sesion->tecla({Tecla::Intro}); }
};

int descriptores()
{
    int n = 0;
    for ([[maybe_unused]] const auto& e : std::filesystem::directory_iterator("/proc/self/fd"))
        ++n;
    return n;
}

// La carpeta de inicio del sftp-server de las pruebas: la de verdad no se toca.
std::string casaPrueba;

// Lo que se lee con esta función es corto.
std::string leer(const std::filesystem::path& p)
{
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
void poner(const std::filesystem::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }

int parciales(const std::filesystem::path& p)
{
    int n = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(p))
        n += e.path().filename().string().starts_with(".roxy-");
    return n;
}

void sftp(ServidorDao& servidores, LlaveDao& llaves, const ServidorDto& s, pid_t servidor, bool copias)
{
    namespace fs = std::filesystem;
    char plantilla[] = "/tmp/roxy-sftp-XXXXXX";
    const fs::path raiz = mkdtemp(plantilla), l = raiz / "local", r = raiz / "remoto";
    fs::create_directories(l);
    fs::create_directories(r);
    {
        ArchivosReal a(servidores, llaves);
        int huellas = 0;
        a.alPedirHuella = [&](const HuellaDto&, std::function<void(bool)> f) { ++huellas; f(true); };
        a.alPedirSecreto = [](int64_t, const std::string&, std::function<void(std::optional<std::string>)> f) { f({}); };
        SistemaArchivos& rem = a.remoto(s.id);
        const auto listar = [&](SistemaArchivos& de, const std::string& c) {
            std::optional<ListadoDto> hay;
            de.listar(c, [&hay](ListadoDto x) { hay = std::move(x); });
            comprobar(espera([&] { return hay.has_value(); }), "contesta a listar");
            return hay.value_or(ListadoDto {"nada", {}, {}});
        };
        const auto op = [&](const std::function<void(SistemaArchivos::AlTerminar)>& f) {
            std::optional<std::string> e;
            f([&e](const std::string& x) { e = x; });
            espera([&] { return e.has_value(); });
            return e.value_or("sin respuesta");
        };
        const auto copiar = [&](Sentido sentido, const fs::path& de, const fs::path& hasta, int seg = 30) {
            TransferenciaDto t;
            t.sentido = sentido;
            t.servidorId = s.id;
            t.origen = de;
            t.destino = hasta;
            a.encolar(t);
            const size_t i = a.transferencias().size() - 1;
            espera([&] { return a.transferencias()[i].fase > FaseTransferencia::Activa; }, seg);
            return a.transferencias()[i];
        };

        ListadoDto casa = listar(rem, "");
        comprobar(casa.error.empty() && casa.carpeta.starts_with('/') && huellas == 1, "carpeta de inicio: " + casa.carpeta + casa.error);
        comprobar(listar(rem, "/no/existe").error.find("no existe") != std::string::npos, "carpeta que no existe");
        comprobar(listar(rem, "/root").error.find("permiso") != std::string::npos, "carpeta sin permiso");
        comprobar(listar(rem, r.string() + "/../remoto/").carpeta == r, "«..» se resuelve");

        if (!copias) {
        // Nombres raros, enlaces y permisos.
        fs::create_directories(l / "sitio/dentro/vacía");
        poner(l / "sitio/ñandú 漢 'comillas' $x.txt", "hola");
        poner(l / "sitio/vacio", "");
        poner(l / "sitio/dentro/guion.sh", "#!/bin/sh\n");
        fs::permissions(l / "sitio/dentro/guion.sh", fs::perms(0755));
        fs::create_symlink("vacio", l / "sitio/enlace");
        TransferenciaDto t = copiar(Sentido::Subida, l / "sitio", r / "sitio");
        comprobar(t.fase == FaseTransferencia::Lista && t.total == 14 && t.hechos == 14, "subir una carpeta: " + t.error);
        comprobar(leer(r / "sitio/ñandú 漢 'comillas' $x.txt") == "hola" && fs::is_empty(r / "sitio/dentro/vacía")
                      && fs::is_regular_file(fs::symlink_status(r / "sitio/enlace")), "llega entera");
        comprobar((fs::status(r / "sitio/dentro/guion.sh").permissions() & fs::perms::owner_exec) != fs::perms::none, "conserva el permiso de ejecución");
        t = copiar(Sentido::Bajada, r / "sitio", l / "vuelta");
        comprobar(t.fase == FaseTransferencia::Lista && leer(l / "vuelta/ñandú 漢 'comillas' $x.txt") == "hola"
                      && fs::exists(l / "vuelta/vacio") && fs::is_directory(l / "vuelta/dentro/vacía"), "y vuelve: " + t.error);
        fs::create_directory_symlink(r, r / "sitio/bucle");
        t = copiar(Sentido::Bajada, r / "sitio", l / "bucle");
        comprobar(t.fase == FaseTransferencia::Fallida && t.error.find("salvo 1") != std::string::npos && fs::exists(l / "bucle/vacio"), "no sigue enlaces que dan vueltas: " + t.error);

        // Reemplazar.
        poner(r / "config", "viejo");
        fs::permissions(r / "config", fs::perms(0640));
        fs::create_symlink("config", r / "a-config");
        poner(l / "config", "nuevo contenido");
        t = copiar(Sentido::Subida, l / "config", r / "a-config");
        comprobar(leer(r / "config") == "nuevo contenido" && fs::is_symlink(r / "a-config") && fs::status(r / "config").permissions() == fs::perms(0640), "reemplazar respeta permisos y enlaces: " + t.error);
        poner(l / "destino", "x");
        fs::permissions(l / "destino", fs::perms(0600));
        t = copiar(Sentido::Bajada, r / "config", l / "destino");
        comprobar(leer(l / "destino") == "nuevo contenido" && fs::status(l / "destino").permissions() == fs::perms(0600), "también al bajar");
        fs::create_directory(r / "fija");
        poner(r / "fija/f", "antes");
        fs::permissions(r / "fija", fs::perms(0555));
        t = copiar(Sentido::Subida, l / "config", r / "fija/f");
        comprobar(leer(r / "fija/f") == "nuevo contenido", "sin permiso en la carpeta, escribe en el archivo: " + t.error);
        t = copiar(Sentido::Subida, l / "config", r / "fija/otro");
        comprobar(t.fase == FaseTransferencia::Fallida && t.error.find("permiso") != std::string::npos, "y si no puede, lo dice: " + t.error);
        fs::permissions(r / "fija", fs::perms(0755));
        t = copiar(Sentido::Bajada, "/proc/version", l / "version");
        comprobar(leer(l / "version").starts_with("Linux"), "archivos que dicen medir 0");
        t = copiar(Sentido::Bajada, r / "config", l / "sitio");
        comprobar(t.fase == FaseTransferencia::Fallida && fs::is_directory(l / "sitio"), "un archivo no pisa una carpeta: " + t.error);

        // Operaciones.
        comprobar(op([&](auto f) { rem.crearCarpeta(r / "nueva", f); }).empty() && fs::is_directory(r / "nueva"), "crear carpeta");
        comprobar(!op([&](auto f) { rem.crearCarpeta(r / "nueva", f); }).empty(), "no dos veces");
        comprobar(op([&](auto f) { rem.renombrar(r / "nueva", r / "otra", f); }).empty() && fs::exists(r / "otra"), "renombrar");
        comprobar(!op([&](auto f) { rem.renombrar(r / "otra", r / "config", f); }).empty() && fs::exists(r / "config"), "renombrar no pisa nada");
        comprobar(op([&](auto f) { rem.eliminar(r / "sitio", f); }).empty() && !fs::exists(r / "sitio") && fs::exists(r / "config"), "eliminar no sigue enlaces");
        // Permisos.
        const auto modo = [](const fs::path& p) { return uint32_t(fs::status(p).permissions()); };
        for (SistemaArchivos* de : {&rem, &a.local()}) {
            const fs::path p = de == &rem ? r / "permisos" : l / "permisos";
            fs::create_directories(p / "dentro");
            poner(p / "dentro/guion", "x");
            poner(p / "dentro/nota", "x");
            poner(p.parent_path() / "fuera", "x");
            fs::permissions(p / "dentro/guion", fs::perms(0700));
            fs::permissions(p / "dentro/nota", fs::perms(0600));
            fs::permissions(p.parent_path() / "fuera", fs::perms(0600));
            fs::permissions(p / "dentro", fs::perms(0500));
            fs::create_symlink("../fuera", p / "enlace");
            comprobar(op([&](auto f) { de->cambiarPermisos(p / "dentro/nota", 0640, false, f); }).empty() && modo(p / "dentro/nota") == 0640, "cambiar permisos");
            const std::string e = op([&](auto f) { de->cambiarPermisos(p, 0755, true, f); });
            comprobar(e.empty() && modo(p) == 0755 && modo(p / "dentro") == 0755 && modo(p / "dentro/guion") == 0755 && modo(p / "dentro/nota") == 0644,
                      "también lo de dentro, y ejecutar solo lo que ya se podía: " + e);
            comprobar(modo(p.parent_path() / "fuera") == 0600, "sin seguir enlaces");
            const ListadoDto hay = listar(*de, p / "dentro");
            comprobar(hay.entradas.size() == 2 && hay.entradas[0].cuando > 1'700'000'000 && (hay.entradas[0].modo == 0755 || hay.entradas[0].modo == 0644), "listar da fecha y permisos");
            comprobar(!op([&](auto f) { de->cambiarPermisos(p / "nada", 0644, false, f); }).empty(), "permisos de lo que no existe");
            fs::remove_all(p);
            fs::remove(p.parent_path() / "fuera");
        }
        SistemaArchivos& loc = a.local();
        fs::create_directory_symlink(r, l / "vuelta/fuera");
        comprobar(op([&](auto f) { loc.eliminar(l / "vuelta", f); }).empty() && fs::exists(r / "config"), "en local tampoco");
        comprobar(!op([&](auto f) { loc.renombrar(l / "config", l / "destino", f); }).empty() && leer(l / "config") == "nuevo contenido", "ni pisa al renombrar");
        comprobar(listar(loc, l).entradas.size() == 5, "listar este equipo");


        // La llave, en una casa aparte.
        const auto instalar = [&](const std::string& publica) {
            std::string r = "sin respuesta";
            bool llego = false;
            a.instalarLlave(s.id, publica, [&](const std::string& e, bool ya) { r = !e.empty() ? e : ya ? "ya" : "nueva"; llego = true; });
            espera([&] { return llego; });
            return r;
        };
        const fs::path casa = casaPrueba, llaves = casa / ".ssh/authorized_keys";
        comprobar(instalar("ssh-ed25519 AAAAuno a@b") == "nueva" && leer(llaves) == "ssh-ed25519 AAAAuno a@b\n"
                      && fs::status(llaves).permissions() == fs::perms(0600), "instalar una llave");
        comprobar(instalar("ssh-ed25519 AAAAuno otro nombre") == "ya", "no dos veces");
        poner(llaves, "# nota\nssh-rsa AAAAvieja sin salto");
        comprobar(instalar("ssh-ed25519 AAAAdos c") == "nueva" && leer(llaves) == "# nota\nssh-rsa AAAAvieja sin salto\nssh-ed25519 AAAAdos c\n", "respeta las que había");
        } else {
        // Grandes.
        std::string mucho(200'000'003, '\0');
        std::mt19937_64 g(1);
        for (size_t i = 0; i + 8 <= mucho.size(); i += 8)
            *reinterpret_cast<uint64_t*>(mucho.data() + i) = g();
        poner(l / "grande", mucho);
        auto t0 = std::chrono::steady_clock::now();
        const auto tarda = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
        TransferenciaDto t = copiar(Sentido::Subida, l / "grande", r / "grande", 60);
        std::printf("    subir 200 MB: %.1f s\n", tarda());
        comprobar(leer(r / "grande") == mucho, "200 MB suben iguales: " + t.error);
        t0 = std::chrono::steady_clock::now();
        t = copiar(Sentido::Bajada, r / "grande", l / "grande2", 60);
        std::printf("    bajar 200 MB: %.1f s\n", tarda());
        comprobar(leer(l / "grande2") == mucho && t.hechos == mucho.size(), "y bajan iguales: " + t.error);

        // Usar el servidor durante una copia, y cancelarla.
        for (const Sentido como : {Sentido::Subida, Sentido::Bajada}) {
            TransferenciaDto n;
            n.sentido = como;
            n.servidorId = s.id;
            n.origen = como == Sentido::Subida ? l / "grande" : r / "grande";
            n.destino = como == Sentido::Subida ? r / "cancelada" : l / "cancelada";
            a.encolar(n);
            const size_t i = a.transferencias().size() - 1;
            espera([&] { return a.transferencias()[i].hechos > 0; });
            const bool ok = listar(rem, r).error.empty();
            comprobar(ok && a.transferencias()[i].fase == FaseTransferencia::Activa, "se puede listar mientras se copia");
            a.encolar(n);
            a.cancelar(a.transferencias()[i + 1].id);
            comprobar(a.transferencias()[i + 1].fase == FaseTransferencia::Cancelada, "cancelar una en cola");
            a.cancelar(a.transferencias()[i].id);
            comprobar(espera([&] { return a.transferencias()[i].fase == FaseTransferencia::Cancelada; }), "cancelar a medias");
            comprobar(!fs::exists(n.destino) && parciales(raiz) == 0, "sin dejar restos");
            a.reintentar(a.transferencias()[i].id);
            comprobar(espera([&] { return a.transferencias()[i].fase == FaseTransferencia::Lista; }, 60) && fs::file_size(n.destino) == mucho.size(), "y reintentarla");
        }

        // Se cae y se vuelve.
        TransferenciaDto n;
        n.servidorId = s.id;
        n.origen = l / "grande";
        n.destino = r / "caida";
        a.encolar(n);
        espera([&] { return a.transferencias().back().hechos > 0; });
        std::system(("pkill -9 -P " + std::to_string(servidor)).c_str());
        comprobar(espera([&] { return a.transferencias().back().fase == FaseTransferencia::Fallida; }), "se nota la caída: " + a.transferencias().back().error);
        comprobar(listar(rem, r).error.empty() && huellas == 2, "y después vuelve a conectar");
        a.reintentar(a.transferencias().back().id);
        comprobar(espera([&] { return a.transferencias().back().fase == FaseTransferencia::Lista; }, 60), "reintentar tras la caída");
        a.encolar(n);
        espera([&] { return a.transferencias().back().fase == FaseTransferencia::Activa; });
        t0 = std::chrono::steady_clock::now();
        a.limpiar();
        comprobar(a.transferencias().size() == 1, "limpiar deja la que está en marcha");
        }
    }
    comprobar(true, "cerrar en plena copia no se cuelga");
    fs::remove_all(raiz);
}

// Abrir un archivo del servidor, guardarlo y que llegue. El editor es de mentira.
void edicion(ServidorDao& servidores, LlaveDao& llaves, const ServidorDto& s)
{
    namespace fs = std::filesystem;
    char plantilla[] = "/tmp/roxy-sftp-XXXXXX";
    const fs::path raiz = mkdtemp(plantilla);
    std::string abierto;
    fs::path copia;
    {
        Ventana ventana;
        ventana.window().show();
        ArchivosReal a(servidores, llaves);
        a.alPedirHuella = [](const HuellaDto&, std::function<void(bool)> f) { f(true); };
        int veces = 0;
        EdicionController ed(ventana, a, servidores, [&](const std::string& r, std::function<void(const std::string&)> fin) {
            abierto = r;
            ++veces;
            fin({});
        });
        a.alCompletar = [&](const TransferenciaDto& t) { ed.acabo(t); };
        const auto visto = [&](const fs::path& p) {
            std::optional<ListadoDto> l;
            a.remoto(s.id).listar(p.parent_path(), [&](ListadoDto x) { l = std::move(x); });
            espera([&] { return l.has_value(); });
            const auto it = std::ranges::find(l->entradas, p.filename().string(), &EntradaDto::nombre);
            return it == l->entradas.end() ? EntradaDto() : *it;
        };
        const auto pausa = [](int ms) { ui::TestDriver::waitFor([] { return false; }, std::chrono::milliseconds(ms)); };
        const fs::path r = raiz / "nginx.conf";
        poner(r, "uno");
        fs::permissions(r, fs::perms(0640));
        ed.abrir(s.id, r, visto(r));
        comprobar(espera([&] { return veces == 1; }) && leer(abierto) == "uno" && fs::path(abierto).filename() == "nginx.conf", "se baja y se abre");
        copia = abierto;
        comprobar(fs::status(copia.parent_path()).permissions() == fs::perms(0700), "la copia solo la ve el usuario");
        comprobar(a.transferencias().empty() && ed.sinGuardar().empty(), "sin ensuciar la lista");
        poner(copia, "dos, más largo");
        comprobar(ed.sinGuardar().size() == 1, "se sabe que hay cambios");
        comprobar(espera([&] { return leer(r) == "dos, más largo"; }) && espera([&] { return ed.sinGuardar().empty(); }), "al guardar, sube");
        comprobar(fs::status(r).permissions() == fs::perms(0640), "con los permisos que tenía");
        pausa(300);
        // Como muchos editores: escribir otro y ponerlo en su sitio.
        poner(copia.string() + ".tmp", "tres");
        fs::rename(copia.string() + ".tmp", copia);
        comprobar(espera([&] { return leer(r) == "tres"; }), "y otra vez, si el editor lo reemplaza");
        espera([&] { return ed.sinGuardar().empty(); });
        pausa(300);
        // Otro lo cambia mientras.
        ui::TestDriver ver(ventana.window(), [](const std::string& m) { comprobar(false, m); });
        poner(r, "de otra persona");
        poner(copia, "mío");
        comprobar(espera([&] { return ver.dialog() != nullptr; }) && leer(r) == "de otra persona", "si cambió en el servidor, pregunta");
        if (ver.dialog()) {
            ui::TestDriver d(*ver.dialog(), [](const std::string& m) { comprobar(false, m); });
            d.layout();
            d.clickText("Cancelar");
        }
        espera([&] { return ver.dialog() == nullptr; });
        pausa(600);
        comprobar(leer(r) == "de otra persona" && ed.sinGuardar().size() == 1, "y se respeta la respuesta");
        ed.abrir(s.id, r, visto(r));
        comprobar(espera([&] { return veces == 2; }) && leer(copia) == "mío", "volver a abrir no pierde lo que no se subió");
        poner(copia, "mío, seguro");
        espera([&] { return ver.dialog() != nullptr; });
        if (ver.dialog()) {
            ui::TestDriver d(*ver.dialog(), [](const std::string& m) { comprobar(false, m); });
            d.layout();
            d.clickText("Reemplazar");
        }
        comprobar(espera([&] { return leer(r) == "mío, seguro"; }) && espera([&] { return ed.sinGuardar().empty(); }), "o se reemplaza");
        pausa(300);
        poner(r, "nuevo del servidor");
        ed.abrir(s.id, r, visto(r));
        comprobar(espera([&] { return veces == 3; }) && leer(copia) == "nuevo del servidor", "al abrirlo otra vez, lo último");
        pausa(700);
        comprobar(leer(r) == "nuevo del servidor" && ed.sinGuardar().empty() && ver.dialog() == nullptr, "bajarlo no lo vuelve a subir");
        // Sin permiso para escribir.
        const fs::path fija = raiz / "fija";
        fs::create_directory(fija);
        poner(fija / "solo-leer", "a");
        fs::permissions(fija / "solo-leer", fs::perms(0444));
        fs::permissions(fija, fs::perms(0555));
        ed.abrir(s.id, fija / "solo-leer", visto(fija / "solo-leer"));
        espera([&] { return veces == 4; });
        fs::permissions(abierto, fs::perms(0600));
        poner(abierto, "b");
        comprobar(espera([&] { return a.transferencias().size() == 1 && a.transferencias()[0].fase == FaseTransferencia::Fallida; })
                      && leer(fija / "solo-leer") == "a" && ed.sinGuardar().size() == 1, "si no se puede, se dice y no se da por guardado");
        fs::permissions(fija, fs::perms(0755));
        a.alCompletar = {};
    }
    comprobar(!fs::exists(copia) && !fs::exists(copia.parent_path()), "al salir no quedan copias");
    fs::remove_all(raiz);
}

} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    if (argc < 3)
        return 2;
    const std::string grupo = argv[2];
    std::random_device azar;
    const std::string clave = "c" + std::to_string(azar()) + std::to_string(azar());

    LlaveReal generador;
    const LlaveCreadaDto k = generador.generar("prueba", TipoLlave::Ed25519, "una frase");
    comprobar(k.error.empty() && k.llave.publica.starts_with("ssh-ed25519 AAAA") && k.llave.huella.starts_with("SHA256:")
                  && k.privada.find("OPENSSH PRIVATE KEY") != std::string::npos, "generar una llave con frase");
    const std::string b64 = k.llave.publica.substr(12, k.llave.publica.rfind(' ') - 12);
    if (grupo == "llaves") {
        const auto t0 = std::chrono::steady_clock::now();
        const LlaveCreadaDto r = generador.generar("rsa", TipoLlave::Rsa4096, {});
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        std::printf("    RSA 4096 en %d ms\n", int(ms));
        comprobar(r.error.empty() && r.llave.publica.starts_with("ssh-rsa AAAA"), "generar RSA: " + r.error + r.llave.publica.substr(0, 20));
    const std::filesystem::path archivo = std::filesystem::temp_directory_path() / ("roxy-prueba-" + std::to_string(getpid()));
    std::ofstream(archivo) << k.privada;
    const LlaveCreadaDto i = generador.importar(archivo);
    comprobar(i.error.empty() && i.llave.conFrase && i.llave.huella == k.llave.huella, "importar una llave con frase");
    std::ofstream(archivo) << k.llave.publica;
    comprobar(!generador.importar(archivo).error.empty(), "una pública no se importa como privada");
    std::filesystem::remove(archivo);
    std::ofstream(archivo) << generador.generar("sin", TipoLlave::Ed25519, {}).privada;
    const LlaveCreadaDto sin = generador.importar(archivo);
    comprobar(sin.error.empty() && !sin.llave.conFrase, "generar e importar sin frase");
    std::filesystem::permissions(archivo, std::filesystem::perms::owner_read);
    comprobar(std::system(("ssh-keygen -y -f " + archivo.string() + " >/dev/null").c_str()) == 0, "OpenSSH la entiende");
    std::filesystem::remove(archivo);
    }

    if (grupo == "sftp" || grupo == "copias" || grupo == "edicion") {
        const char* const donde = std::getenv("ROXY_SFTP_SERVER");
        if (!donde && access("/usr/lib/openssh/sftp-server", X_OK) != 0) {
            std::printf("No está el sftp-server de OpenSSH: no se prueba.\n");
            return 77;
        }
        setenv("ROXY_SFTP_SERVER", "/usr/lib/openssh/sftp-server", 0);
        char plantilla[] = "/tmp/roxy-casa-XXXXXX";
        casaPrueba = mkdtemp(plantilla);
        setenv("ROXY_CASA", casaPrueba.c_str(), 1);
    }

    ServidorMemoriaDao servidores(false);
    LlaveMemoriaDao llaves(false);
    const int64_t llaveId = llaves.guardar(k.llave, k.privada);
    const auto alta = [&](int puerto, const std::string& c, Autenticacion a = Autenticacion::Contrasena) {
        return *servidores.buscar(servidores.guardar({0, "", "127.0.0.1", puerto, "ana", a, a == Autenticacion::Llave ? llaveId : 0}, c));
    };
    Servidor normal(argv[1], clave, b64, "password");
    Servidor preguntas(argv[1], clave, "", "kbdint");
    Servidor doble(argv[1], clave, "", "2fa");
    comprobar(normal.puerto && preguntas.puerto && doble.puerto, "los servidores de prueba arrancan");
    const int antes = descriptores();
    {
        SshReal ssh(servidores, llaves);
        if (grupo == "terminal") {
            Prueba p(ssh, alta(normal.puerto, clave));
            comprobar(p.entra(), "entrar con contraseña: " + p.estado.mensaje);
            comprobar(p.huella.tipo == "Ed25519" && p.huella.huella.starts_with("SHA256:"), "se enseña la huella");
            comprobar(p.dice("listo$"), "llega el indicador");
            p.orden("stty size; echo $((6*7))ok");
            comprobar(p.dice("20 90") && p.dice("42ok"), "tamaño y órdenes");
            p.sesion->redimensionar(100, 30);
            p.orden("clear; stty size");
            comprobar(p.dice("30 100"), "cambia el tamaño");
            p.orden("clear; printf '\\033[1;38;2;1;2;3mñ漢😀\\033[0;4;31mR\\033[0m\\n'; cat");
            comprobar(espera([&] { return p.texto().starts_with("ñ漢😀R\n"); }), "UTF-8, anchos y emojis");
            bool color = false, raya = false;
            for (const CeldaDto& c : p.pantalla.celdas) {
                color |= c.c == U'漢' && c.texto == (kColorRgb | 0x010203) && c.negrita;
                raya |= c.c == U'R' && c.texto == 1 && c.subrayada;
            }
            comprobar(color && raya, "colores y estilos");
            p.sesion->escribir("\x03");
            comprobar(p.dice("^C"), "Ctrl+C");
            p.orden("clear; seq 1 3000; echo fin-$((1+1))");
            comprobar(p.dice("fin-2"), "salida larga");
            comprobar(p.pantalla.historial > 2900, "queda en el historial");
            const std::string todo = p.sesion->leer({p.pantalla.primera - 2900, 0}, {p.pantalla.primera, 0});
            comprobar(todo.find("\n1500\n1501\n") != std::string::npos, "el historial está completo");
            p.sesion->rueda(-5, 0, 0);
            comprobar(p.pantalla.subidas == 5, "la rueda sube");
            p.orden("clear; seq 1 500 | less");
            comprobar(p.dice("\n25\n"), "less a pantalla completa");
            p.sesion->tecla({Tecla::AvPag});
            comprobar(p.dice("\n55\n"), "AvPág en less");
            p.sesion->tecla({Tecla::Arriba});
            p.sesion->rueda(-3, 0, 0);
            comprobar(espera([&] { return p.texto().starts_with("26\n"); }), "flechas y rueda en less");
            p.sesion->escribir("q");
            comprobar(p.dice("listo$"), "salir de less");
            p.orden("clear; printf '\\033[?1000;1006h'; stty -echo; cat -v");
            comprobar(espera([&] { return p.pantalla.raton; }), "un programa pide el ratón");
            p.sesion->raton(1, true, 4, 2);
            p.sesion->raton(1, false, 4, 2);
            p.sesion->tecla({Tecla::Intro});
            comprobar(p.dice("[<0;5;3M") && p.dice("[<0;5;3m"), "y recibe los clics");
            p.sesion->escribir("\x03");
            p.dice("listo$"); // Ctrl+C tira lo que se escriba antes
            p.orden("stty echo; printf '\\033[?1000l'");
            comprobar(espera([&] { return !p.pantalla.raton; }), "hasta que lo suelta");
            p.orden("clear");
            espera([&] { return p.texto().starts_with("listo$"); });
            p.sesion->pegar("echo uno\necho dos\033[201~\n");
            comprobar(espera([&] { return p.texto().find("dos[201~") != std::string::npos; })
                          && p.texto().find("\nuno\n") == std::string::npos, "lo pegado no se ejecuta solo ni cuela escapes");
        }
        if (grupo == "caudal") {
            Prueba p(ssh, alta(normal.puerto, clave));
            comprobar(p.entra() && p.dice("listo$"), "entrar");
            p.sesion->redimensionar(100, 30);
            const auto t0 = std::chrono::steady_clock::now();
            p.orden("clear; head -c 30000000 /dev/zero | tr '\\0' 'x' | fold -w 99; echo todo-$((2+2))");
            comprobar(p.dice("todo-4", 60), "30 MB sin perderse");
            std::printf("    en %.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            p.orden("clear; yes");
            espera([&] { return p.texto().starts_with("y\ny"); });
            const auto t1 = std::chrono::steady_clock::now();
            p.sesion->escribir("\x03");
            comprobar(p.dice("^C", 40), "Ctrl+C detiene un torrente");
            const double tarda = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
            std::printf("    en %.2f s\n", tarda);
#if !defined(__SANITIZE_ADDRESS__) && !defined(__SANITIZE_THREAD__) // con ellos todo va mucho más lento
            comprobar(tarda < 3, "y lo hace enseguida");
#endif
            // Entrada mayor que la ventana del canal.
            p.orden("clear; stty raw -echo; head -c 5000000 | wc -c; stty sane");
            espera([] { return false; }, 1);
            p.sesion->escribir(std::string(5'000'000, 'z'));
            comprobar(p.dice("5000000", 60), "enviar 5 MB");
            p.orden("exit");
            comprobar(espera([&] { return p.estado.fase == FaseSesion::Desconectada; }) && p.estado.mensaje == "La sesión terminó.", "exit termina la sesión: " + p.estado.mensaje);
            comprobar(!p.pantalla.cursorVisible, "sin cursor al acabar");
            p.sesion->conectar();
            comprobar(p.entra() && p.dice("listo$"), "reconectar");
            p.orden("kill -9 $(awk '/PPid/{print $2}' /proc/$$/status)");
            comprobar(espera([&] { return p.estado.fase == FaseSesion::Desconectada; }) && p.estado.mensaje.find("perdió") != std::string::npos, "se nota una caída: " + p.estado.mensaje);
        }
        if (grupo == "entrar") {
        {
            Prueba p(ssh, alta(normal.puerto, "mala"));
            comprobar(p.falla("no son correctos"), "contraseña incorrecta");
        }
        {
            Prueba p(ssh, alta(normal.puerto, ""));
            comprobar(p.falla("cancelada") && p.preguntas == 1, "sin contraseña se pide, y se puede cancelar");
            p.secreto = clave;
            p.sesion->conectar();
            comprobar(p.entra(), "y con ella entra");
        }
        {
            Prueba p(ssh, alta(normal.puerto, clave));
            p.aceptar = false;
            comprobar(p.falla("identidad"), "huella rechazada");
        }
        {
            Prueba p(ssh, alta(normal.puerto, {}, Autenticacion::Llave));
            p.secreto = "una frase";
            comprobar(p.entra() && p.pregunta.find("Frase") == 0, "entrar con llave y frase: " + p.estado.mensaje);
        }
        {
            Prueba p(ssh, alta(normal.puerto, {}, Autenticacion::Llave));
            p.secreto = "otra";
            comprobar(p.falla("frase de paso no es correcta"), "frase incorrecta");
        }
        {
            Prueba p(ssh, alta(preguntas.puerto, clave));
            comprobar(p.entra() && p.preguntas == 0, "keyboard-interactive con la contraseña guardada: " + p.estado.mensaje);
        }
        {
            Prueba p(ssh, alta(doble.puerto, clave));
            p.secreto = "123456";
            comprobar(p.entra() && p.pregunta == "Codigo:", "contraseña y después un código: " + p.estado.mensaje);
        }
        {
            Prueba p(ssh, alta(1, clave));
            comprobar(p.falla("rechazó"), "puerto cerrado");
        }
        {
            ServidorDto s = alta(22, clave);
            s.id = 0;
            s.host = "no-existe.invalid";
            Prueba p(ssh, s);
            comprobar(p.falla("No se encontró"), "nombre que no existe");
        }
        }
        if (grupo == "sftp" || grupo == "copias")
            sftp(servidores, llaves, alta(normal.puerto, clave), normal.pid, grupo == "copias");
        if (grupo == "edicion")
            edicion(servidores, llaves, alta(normal.puerto, clave));
        if (grupo == "cortes") {
        const auto t0 = std::chrono::steady_clock::now();
        for (int n = 0; n < 20; ++n) {
            Prueba p(ssh, alta(normal.puerto, clave));
            espera([] { return false; }, 0);
            usleep(useconds_t(n * 4000)); // cortar en momentos distintos
        }
        comprobar(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(4), "cerrar a medias no bloquea");
        }
    }
    if (!casaPrueba.empty())
        std::filesystem::remove_all(casaPrueba);
    espera([] { return false; }, 1);
    std::printf("    descriptores: %d antes, %d después\n", antes, descriptores());
    for (const auto& e : std::filesystem::directory_iterator("/proc/self/fd")) {
        std::error_code err;
        if (descriptores() > antes)
            std::printf("    %s\n", std::filesystem::read_symlink(e, err).c_str());
    }
    // El vigilante de archivos del toolkit es uno, y se queda para la próxima vez.
    comprobar(descriptores() <= antes + (grupo == "edicion"), "no quedan descriptores abiertos");
    std::printf(fallos ? "%d fallos\n" : "Todo bien\n", fallos);
    return fallos ? 1 : 0;
}
