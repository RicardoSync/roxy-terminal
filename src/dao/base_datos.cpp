#include "dao/base_datos.h"

#include <cerrno>
#include <cstring>
#include <filesystem>

#define SQLITE_HAS_CODEC // para sqlite3_key()
#include <sqlite3.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <unistd.h>

#include "util/texto.h"

namespace {

constexpr int kVersion = 2;

// Solo para el dueño, desde antes de que SQLite escriba nada.
struct SoloDueno
{
    const mode_t antes = umask(077);
    ~SoloDueno() { umask(antes); }
};

} // namespace

BaseDatos::BaseDatos(const std::string& archivo, const std::string& clave)
{
    const SoloDueno permisos;
    if (sqlite3_open(archivo.c_str(), &m_bd) != SQLITE_OK) {
        const std::string e = sqlite3_errmsg(m_bd);
        sqlite3_close(m_bd);
        throw ErrorBase("No se pudo abrir la base de datos: " + e);
    }
    try {
        sqlite3_busy_timeout(m_bd, 5000);
        // Clave ya aleatoria: sin derivarla otra vez.
        std::string cruda = "x'" + clave + "'";
        const int r = sqlite3_key(m_bd, cruda.data(), int(cruda.size()));
        texto::olvidar(cruda);
        if (r != SQLITE_OK)
            throw ErrorBase("No se pudo cifrar la base de datos.");
        // Con una clave equivocada falla aquí.
        if (sqlite3_exec(m_bd, "SELECT count(*) FROM sqlite_master", nullptr, nullptr, nullptr) == SQLITE_NOTADB)
            throw ErrorClave("Los datos guardados no se pueden descifrar: el archivo está dañado o su clave es otra.");
        ejecutar("PRAGMA foreign_keys = ON; PRAGMA secure_delete = ON; PRAGMA temp_store = MEMORY; PRAGMA synchronous = FULL");
        crearTablas();
    } catch (...) {
        sqlite3_close_v2(m_bd);
        throw;
    }
}

BaseDatos::~BaseDatos() { sqlite3_close_v2(m_bd); }

void BaseDatos::ejecutar(const char* sql)
{
    if (sqlite3_exec(m_bd, sql, nullptr, nullptr, nullptr) != SQLITE_OK)
        throw ErrorBase(std::string("Falló la base de datos: ") + sqlite3_errmsg(m_bd));
}

int64_t BaseDatos::ultimoId() const { return sqlite3_last_insert_rowid(m_bd); }

void BaseDatos::crearTablas()
{
    Transaccion t(*this);
    int64_t version = 0;
    {
        Consulta c(*this, "PRAGMA user_version");
        if (c.fila())
            version = c.entero(0);
    }
    if (version > kVersion)
        throw ErrorBase("Los datos son de una versión más nueva de la aplicación. Actualízala para abrirlos.");
    if (version < 1)
        // AUTOINCREMENT: el número de algo borrado no se vuelve a usar.
        ejecutar(R"(
            CREATE TABLE llave(
                id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL, tipo INTEGER NOT NULL,
                huella TEXT NOT NULL, publica TEXT NOT NULL, creada TEXT NOT NULL,
                con_frase INTEGER NOT NULL, privada TEXT NOT NULL);
            CREATE TABLE servidor(
                id INTEGER PRIMARY KEY AUTOINCREMENT, etiqueta TEXT NOT NULL, host TEXT NOT NULL,
                puerto INTEGER NOT NULL, usuario TEXT NOT NULL, con_llave INTEGER NOT NULL,
                llave_id INTEGER REFERENCES llave(id) ON DELETE SET NULL,
                contrasena TEXT NOT NULL DEFAULT '', ultima_conexion INTEGER NOT NULL DEFAULT 0);
            CREATE TABLE huella(
                host TEXT NOT NULL, puerto INTEGER NOT NULL, tipo TEXT NOT NULL, huella TEXT NOT NULL,
                fecha TEXT NOT NULL, PRIMARY KEY(host, puerto));
            CREATE TABLE ajuste(clave TEXT PRIMARY KEY, valor TEXT NOT NULL);
            PRAGMA user_version = 1;
        )");
    if (version < 2)
        ejecutar(R"(
            CREATE TABLE comando(
                id INTEGER PRIMARY KEY AUTOINCREMENT, nombre TEXT NOT NULL, orden TEXT NOT NULL,
                servidor_id INTEGER REFERENCES servidor(id) ON DELETE SET NULL, ejecutar INTEGER NOT NULL);
            PRAGMA user_version = 2;
        )");
    t.confirmar();
}

void BaseDatos::exportar(const std::string& archivo, const std::string& contrasena)
{
    const SoloDueno permisos;
    // Primero al lado: si falla, la copia anterior sigue ahí.
    const std::string parcial = archivo + ".parcial";
    std::error_code e;
    std::filesystem::remove(parcial, e);
    try {
        Consulta(*this, "ATTACH ? AS copia KEY ?").poner(parcial).poner(contrasena).hacer();
        try {
            ejecutar(("SELECT sqlcipher_export('copia'); PRAGMA copia.user_version = " + std::to_string(kVersion)).c_str());
        } catch (...) {
            sqlite3_exec(m_bd, "DETACH copia", nullptr, nullptr, nullptr);
            throw;
        }
        ejecutar("DETACH copia");
    } catch (const ErrorBase&) {
        std::filesystem::remove(parcial, e);
        throw ErrorBase("No se pudo escribir la copia en esa carpeta.");
    }
    std::filesystem::rename(parcial, archivo, e);
    if (e) {
        std::filesystem::remove(parcial, e);
        throw ErrorBase("No se pudo escribir la copia en esa carpeta.");
    }
}

BaseDatos::Importado BaseDatos::importar(const std::string& archivo, const std::string& contrasena)
{
    std::error_code e;
    // ATTACH crearía el archivo si no existe.
    if (!std::filesystem::is_regular_file(archivo, e) || std::filesystem::file_size(archivo, e) == 0)
        throw ErrorBase("Ese archivo no es una copia de seguridad.");
    int64_t version = 0;
    try {
        Consulta(*this, "ATTACH ? AS copia KEY ?").poner(archivo).poner(contrasena).hacer();
        Consulta c(*this, "PRAGMA copia.user_version");
        if (c.fila())
            version = c.entero(0);
    } catch (const ErrorBase&) {
        sqlite3_exec(m_bd, "DETACH copia", nullptr, nullptr, nullptr);
        throw ErrorBase("La contraseña no es correcta, o el archivo no es una copia de seguridad.");
    }
    Importado n;
    try {
        if (version < 1 || version > kVersion)
            throw ErrorBase("La copia es de una versión más nueva de la aplicación. Actualízala para importarla.");
        Transaccion t(*this);
        const auto cuantos = [this](const char* sql) {
            Consulta c(*this, sql);
            return c.fila() ? int(c.entero(0)) : 0;
        };
        const int llaves = cuantos("SELECT count(*) FROM main.llave");
        const int servidores = cuantos("SELECT count(*) FROM main.servidor");
        ejecutar(R"(
            INSERT INTO main.llave(nombre, tipo, huella, publica, creada, con_frase, privada)
                SELECT nombre, tipo, huella, publica, creada, con_frase, privada FROM copia.llave c
                WHERE NOT EXISTS(SELECT 1 FROM main.llave l WHERE l.huella = c.huella) ORDER BY id;
            INSERT INTO main.servidor(etiqueta, host, puerto, usuario, con_llave, llave_id, contrasena, ultima_conexion)
                SELECT etiqueta, host, puerto, usuario, con_llave,
                    (SELECT l.id FROM main.llave l JOIN copia.llave k ON k.huella = l.huella WHERE k.id = c.llave_id),
                    contrasena, ultima_conexion FROM copia.servidor c
                WHERE NOT EXISTS(SELECT 1 FROM main.servidor s WHERE s.etiqueta = c.etiqueta AND s.host = c.host
                    AND s.puerto = c.puerto AND s.usuario = c.usuario) ORDER BY id;
            INSERT OR IGNORE INTO main.huella SELECT * FROM copia.huella;
        )");
        if (version >= 2) {
            const int comandos = cuantos("SELECT count(*) FROM main.comando");
            ejecutar(R"(
                INSERT INTO main.comando(nombre, orden, servidor_id, ejecutar)
                    SELECT nombre, orden,
                        (SELECT s.id FROM main.servidor s JOIN copia.servidor k ON s.etiqueta = k.etiqueta AND s.host = k.host
                            AND s.puerto = k.puerto AND s.usuario = k.usuario WHERE k.id = c.servidor_id LIMIT 1),
                        ejecutar FROM copia.comando c
                    WHERE NOT EXISTS(SELECT 1 FROM main.comando m WHERE m.nombre = c.nombre AND m.orden = c.orden) ORDER BY id;
            )");
            n.comandos = cuantos("SELECT count(*) FROM main.comando") - comandos;
        }
        n.llaves = cuantos("SELECT count(*) FROM main.llave") - llaves;
        n.servidores = cuantos("SELECT count(*) FROM main.servidor") - servidores;
        t.confirmar();
    } catch (...) {
        sqlite3_exec(m_bd, "DETACH copia", nullptr, nullptr, nullptr);
        throw;
    }
    ejecutar("DETACH copia");
    return n;
}

std::string BaseDatos::claveNueva()
{
    unsigned char b[32];
    size_t n = 0;
    while (n < sizeof b) {
        const ssize_t r = getrandom(b + n, sizeof b - n, 0);
        if (r < 0 && errno != EINTR)
            throw ErrorBase("El sistema no dio números aleatorios.");
        n += r > 0 ? size_t(r) : 0;
    }
    std::string s;
    for (const unsigned char c : b) {
        s += "0123456789abcdef"[c >> 4];
        s += "0123456789abcdef"[c & 15];
    }
    explicit_bzero(b, sizeof b);
    return s;
}

Consulta::Consulta(BaseDatos& base, const char* sql)
    : m_base(base)
{
    if (sqlite3_prepare_v2(base.m_bd, sql, -1, &m_orden, nullptr) != SQLITE_OK)
        throw ErrorBase(std::string("Falló la base de datos: ") + sqlite3_errmsg(base.m_bd));
}

Consulta::~Consulta() { sqlite3_finalize(m_orden); }

Consulta& Consulta::poner(int64_t valor)
{
    sqlite3_bind_int64(m_orden, ++m_parametro, valor);
    return *this;
}

Consulta& Consulta::poner(std::string_view valor)
{
    // Sin puntero sería NULL, no un texto vacío.
    sqlite3_bind_text(m_orden, ++m_parametro, valor.data() ? valor.data() : "", int(valor.size()), SQLITE_STATIC);
    return *this;
}

bool Consulta::fila()
{
    const int r = sqlite3_step(m_orden);
    if (r != SQLITE_ROW && r != SQLITE_DONE)
        throw ErrorBase(std::string("Falló la base de datos: ") + sqlite3_errmsg(m_base.m_bd));
    return r == SQLITE_ROW;
}

void Consulta::hacer()
{
    while (fila()) { }
}

int64_t Consulta::entero(int columna) const { return sqlite3_column_int64(m_orden, columna); }

std::string Consulta::texto(int columna) const
{
    const auto* t = sqlite3_column_text(m_orden, columna);
    return t ? std::string(reinterpret_cast<const char*>(t), size_t(sqlite3_column_bytes(m_orden, columna))) : std::string();
}

Transaccion::~Transaccion()
{
    if (m_hecha)
        return;
    try {
        m_base.ejecutar("ROLLBACK");
    } catch (const ErrorBase&) {
        // SQLite ya la deshizo.
    }
}

void Transaccion::confirmar()
{
    m_base.ejecutar("COMMIT");
    m_hecha = true;
}

std::string carpetaDeDatos(const std::string& raiz)
{
    namespace fs = std::filesystem;
    const fs::path nueva = fs::path(raiz) / "roxy-terminal", antigua = fs::path(raiz) / "termix";
    std::error_code e;
    if (fs::exists(nueva / "datos.db", e) || !fs::exists(antigua / "datos.db", e))
        return nueva;
    fs::rename(antigua, nueva, e);
    return e ? antigua : nueva;
}
