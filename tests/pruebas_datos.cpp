// La base cifrada, en una carpeta temporal, y el llavero del sistema, con una
// clave aparte que se borra al acabar.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <unistd.h>

#include "dao/sqlite_dao.h"
#include "service/llavero.h"
#include "ui/application.h"
#include "ui/test_driver.h"

using namespace cutefish;
namespace fs = std::filesystem;

namespace {

int fallos = 0;

void comprobar(bool bien, const std::string& que)
{
    std::printf("%s %s\n", bien ? "  bien " : "  FALLA", que.c_str());
    fallos += !bien;
}

template<typename F>
std::string error(F f)
{
    try {
        f();
    } catch (const ErrorBase& e) {
        return e.what();
    }
    return {};
}

} // namespace

int main(int argc, char** argv)
{
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    char plantilla[] = "/tmp/roxy-datos-XXXXXX";
    const fs::path carpeta = mkdtemp(plantilla);
    const std::string archivo = carpeta / "datos.db", copia = carpeta / "mía.copia";
    const std::string clave = BaseDatos::claveNueva();
    comprobar(clave.size() == 64 && clave != BaseDatos::claveNueva(), "claves al azar");
    {
        const fs::path raiz = carpeta / "raiz", antigua = raiz / "termix", nueva = raiz / "roxy-terminal";
        const auto dato = [](const fs::path& p) {
            std::ifstream f(p / "datos.db");
            return std::string(std::istreambuf_iterator<char>(f), {});
        };
        comprobar(carpetaDeDatos(raiz) == nueva && !fs::exists(nueva), "sin datos de antes, la carpeta nueva");
        fs::create_directories(antigua);
        std::ofstream(antigua / "datos.db") << "uno";
        comprobar(carpetaDeDatos(raiz) == nueva && dato(nueva) == "uno" && !fs::exists(antigua), "los de Termix se mudan");
        fs::create_directories(antigua);
        std::ofstream(antigua / "datos.db") << "dos";
        comprobar(carpetaDeDatos(raiz) == nueva && dato(nueva) == "uno" && dato(antigua) == "dos", "nunca encima de otros");
        fs::remove(nueva / "datos.db");
        std::ofstream(nueva / "otro") << "x";
        comprobar(carpetaDeDatos(raiz) == antigua && dato(antigua) == "dos", "si no se puede, se usan donde están");
    }
    int64_t id = 0, llaveId = 0;
    {
        BaseDatos b(archivo, clave);
        ServidorSqliteDao s(b);
        LlaveSqliteDao l(b);
        HuellaSqliteDao h(b);
        PreferenciasSqliteDao p(b);
        id = s.guardar({0, "Ñandú 'x'; --", "host.example", 2222, "ana"}, "SECRETO-uno");
        llaveId = l.guardar({0, "k", TipoLlave::Rsa4096, "SHA256:a", "ssh-rsa A k", "hoy", true}, "SECRETO-privada");
        const int64_t otro = s.guardar({0, "", "h2", 22, "eva", Autenticacion::Llave, llaveId}, {});
        ServidorDto e = *s.buscar(id);
        e.puerto = 23;
        s.guardar(e, {});
        comprobar(s.contrasena(id) == "SECRETO-uno" && s.buscar(id)->puerto == 23, "editar sin contraseña conserva la anterior");
        s.marcarConexion(id, 1234);
        s.eliminar(otro);
        comprobar(s.guardar({0, "", "h3", 22, "eva", Autenticacion::Llave, llaveId}, {}) != otro, "los números no se repiten");
        h.guardar({"h", 22, "RSA", "uno", "hoy"});
        h.guardar({"h", 22, "Ed25519", "dos", "hoy"});
        comprobar(h.listar().size() == 1 && h.buscar("h", 22)->huella == "dos" && !h.buscar("h", 23), "una huella por servidor");
        PreferenciasDto pref = p.leer();
        comprobar(pref.tamanoFuente == 11 && pref.confirmarCierre, "ajustes de fábrica");
        pref = {"Hack", 15, 3, false};
        p.guardar(pref);
        ComandoSqliteDao k(b);
        const int64_t uno = k.guardar({0, "Disco", "df -h\nfree", id, false});
        k.guardar({0, "Quién", "SECRETO-orden", 0, true});
        k.guardar({uno, "Disco y memoria", "df -h\nfree", id, false});
        comprobar(k.listar().size() == 2 && k.listar()[0].nombre == "Disco y memoria" && k.listar()[0].servidorId == id && !k.listar()[0].ejecutar, "comandos");
    }
    comprobar((fs::status(archivo).permissions() & (fs::perms::group_all | fs::perms::others_all)) == fs::perms::none, "solo la lee su dueño");
    {
        std::ifstream f(archivo, std::ios::binary);
        const std::string crudo(std::istreambuf_iterator<char>(f), {});
        comprobar(!crudo.empty() && crudo.find("SECRETO") == std::string::npos && crudo.find("host.example") == std::string::npos
                      && !crudo.starts_with("SQLite"), "en el disco no se lee nada");
    }
    bool otraClave = false;
    try {
        BaseDatos(archivo, BaseDatos::claveNueva());
    } catch (const ErrorClave&) {
        otraClave = true;
    }
    comprobar(otraClave, "con otra clave no abre, y se distingue");
    {
        BaseDatos b(archivo, clave);
        ServidorSqliteDao s(b);
        LlaveSqliteDao l(b);
        const auto e = s.buscar(id);
        comprobar(e && e->etiqueta == "Ñandú 'x'; --" && e->ultimaConexion == 1234 && s.contrasena(id) == "SECRETO-uno", "sigue ahí al volver a abrir");
        comprobar(l.privada(llaveId) == "SECRETO-privada" && l.buscar(llaveId)->conFrase && l.buscar(llaveId)->tipo == TipoLlave::Rsa4096, "las llaves también");
        const PreferenciasDto p = PreferenciasSqliteDao(b).leer();
        comprobar(p.fuente == "Hack" && p.tamanoFuente == 15 && p.esquema == 3 && !p.confirmarCierre, "y los ajustes");
        comprobar(error([&] { b.exportar(copia, "contraseña 'larga'"); }).empty(), "exportar");
        comprobar(error([&] { b.exportar(copia, "contraseña 'larga'"); }).empty(), "exportar encima");
        comprobar(!error([&] { b.exportar("/no/existe/x", "12345678"); }).empty(), "exportar donde no se puede");
        const auto n = b.importar(copia, "contraseña 'larga'");
        comprobar(n.servidores == 0 && n.llaves == 0 && s.listar().size() == 2, "importar lo mismo no duplica");
    }
    {
        BaseDatos b(carpeta / "otra.db", BaseDatos::claveNueva());
        ServidorSqliteDao s(b);
        LlaveSqliteDao l(b);
        l.guardar({0, "ocupa el 1", TipoLlave::Ed25519, "SHA256:z", "", "", false}, "z");
        comprobar(!error([&] { b.importar(copia, "otra"); }).empty() && s.listar().empty(), "importar con otra contraseña");
        comprobar(!error([&] { b.importar(carpeta / "no-hay", "x"); }).empty() && !fs::exists(carpeta / "no-hay"), "importar lo que no existe");
        const auto n = b.importar(copia, "contraseña 'larga'");
        const auto todos = s.listar();
        ComandoSqliteDao k(b);
        comprobar(n.comandos == 2 && k.listar().size() == 2 && k.listar()[0].servidorId == todos[0].id, "con sus comandos");
        comprobar(n.servidores == 2 && n.llaves == 1 && todos.size() == 2 && s.contrasena(todos[0].id) == "SECRETO-uno", "importar en otro equipo");
        comprobar(todos.size() == 2 && l.privada(todos[1].llaveId) == "SECRETO-privada", "cada servidor con su llave");
        l.eliminar(todos[1].llaveId);
        comprobar(s.buscar(todos[1].id)->llaveId == 0, "borrar una llave la quita de sus servidores");
        s.eliminar(todos[0].id);
        comprobar(k.listar().size() == 2 && k.listar()[0].servidorId == 0, "borrar un servidor no borra sus comandos");
    }
    {
        // Una base y una copia de la versión anterior, sin comandos.
        const std::string vieja = carpeta / "vieja.db", copiaVieja = carpeta / "vieja.copia", c = BaseDatos::claveNueva();
        {
            BaseDatos b(vieja, c);
            ServidorSqliteDao(b).guardar({0, "de antes", "h", 22, "u"}, "SECRETO-antes");
            b.ejecutar("DROP TABLE comando; PRAGMA user_version = 1");
            b.exportar(copiaVieja, "contraseña");
            Consulta(b, "ATTACH ? AS c KEY ?").poner(copiaVieja).poner("contraseña").hacer();
            b.ejecutar("PRAGMA c.user_version = 1; DETACH c");
        }
        BaseDatos b(vieja, c);
        comprobar(ServidorSqliteDao(b).contrasena(1) == "SECRETO-antes" && ComandoSqliteDao(b).listar().empty(), "se actualiza la base anterior sin perder nada");
        BaseDatos otra(carpeta / "tercera.db", BaseDatos::claveNueva());
        comprobar(otra.importar(copiaVieja, "contraseña").servidores == 1, "y sirve una copia anterior");
    }
    fs::remove_all(carpeta);

    if (std::getenv("DBUS_SESSION_BUS_ADDRESS")) {
        const std::string mia = "pruebas-" + std::to_string(getpid());
        const auto leer = [&](Llavero& l) {
            std::optional<Llavero::Respuesta> r;
            l.leer([&r](const Llavero::Respuesta& x) { r = x; });
            ui::TestDriver::waitFor([&] { return r.has_value(); }, std::chrono::seconds(20));
            return r.value_or(Llavero::Respuesta {"sin respuesta", {}});
        };
        Llavero l(mia);
        auto r = leer(l);
        if (!r.error.empty()) {
            std::printf("El llavero no está disponible: no se prueba (%s)\n", r.error.c_str());
        } else {
            comprobar(r.clave.empty(), "al principio no hay clave");
            comprobar(l.guardar(clave).empty() && leer(l).clave == clave, "guardar y leer");
            Llavero otro(mia);
            comprobar(leer(otro).clave == clave, "otro proceso la encuentra");
            l.eliminar();
            comprobar(leer(l).clave.empty(), "y se borra");
        }
    }
    std::printf(fallos ? "%d fallos\n" : "Todo bien\n", fallos);
    return fallos ? 1 : 0;
}
