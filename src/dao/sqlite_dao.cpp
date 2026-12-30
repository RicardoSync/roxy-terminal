#include "dao/sqlite_dao.h"

#include <algorithm>
#include <charconv>

namespace {

constexpr const char* kServidor =
    "SELECT id, etiqueta, host, puerto, usuario, con_llave, llave_id, ultima_conexion FROM servidor";
constexpr const char* kLlave = "SELECT id, nombre, tipo, huella, publica, creada, con_frase FROM llave";
constexpr const char* kHuella = "SELECT host, puerto, tipo, huella, fecha FROM huella";

ServidorDto servidor(const Consulta& c)
{
    return {c.entero(0), c.texto(1), c.texto(2), int(c.entero(3)), c.texto(4),
            c.entero(5) ? Autenticacion::Llave : Autenticacion::Contrasena, c.entero(6), c.entero(7)};
}

LlaveDto llave(const Consulta& c)
{
    return {c.entero(0), c.texto(1), TipoLlave(std::clamp<int64_t>(c.entero(2), 0, 3)), c.texto(3), c.texto(4),
            c.texto(5), c.entero(6) != 0};
}

HuellaDto huella(const Consulta& c)
{
    return {c.texto(0), int(c.entero(1)), c.texto(2), c.texto(3), c.texto(4)};
}

} // namespace

std::vector<ServidorDto> ServidorSqliteDao::listar()
{
    std::vector<ServidorDto> r;
    for (Consulta c(m_base, (std::string(kServidor) + " ORDER BY id").c_str()); c.fila();)
        r.push_back(servidor(c));
    return r;
}

std::optional<ServidorDto> ServidorSqliteDao::buscar(int64_t id)
{
    Consulta c(m_base, (std::string(kServidor) + " WHERE id = ?").c_str());
    return c.poner(id).fila() ? std::optional(servidor(c)) : std::nullopt;
}

int64_t ServidorSqliteDao::guardar(const ServidorDto& s, const std::optional<std::string>& contrasena)
{
    Transaccion t(m_base);
    const bool conLlave = s.autenticacion == Autenticacion::Llave;
    int64_t id = s.id;
    if (id != 0 && buscar(id)) {
        Consulta(m_base, "UPDATE servidor SET etiqueta = ?, host = ?, puerto = ?, usuario = ?, con_llave = ?, "
                         "llave_id = nullif(?, 0), ultima_conexion = ? WHERE id = ?")
            .poner(s.etiqueta).poner(s.host).poner(s.puerto).poner(s.usuario).poner(conLlave)
            .poner(conLlave ? s.llaveId : 0).poner(s.ultimaConexion).poner(id).hacer();
    } else {
        Consulta(m_base, "INSERT INTO servidor(etiqueta, host, puerto, usuario, con_llave, llave_id, ultima_conexion) "
                         "VALUES(?, ?, ?, ?, ?, nullif(?, 0), ?)")
            .poner(s.etiqueta).poner(s.host).poner(s.puerto).poner(s.usuario).poner(conLlave)
            .poner(conLlave ? s.llaveId : 0).poner(s.ultimaConexion).hacer();
        id = m_base.ultimoId();
    }
    if (conLlave || contrasena)
        Consulta(m_base, "UPDATE servidor SET contrasena = ? WHERE id = ?")
            .poner(conLlave ? std::string_view() : std::string_view(*contrasena)).poner(id).hacer();
    t.confirmar();
    return id;
}

void ServidorSqliteDao::eliminar(int64_t id) { Consulta(m_base, "DELETE FROM servidor WHERE id = ?").poner(id).hacer(); }

std::string ServidorSqliteDao::contrasena(int64_t id)
{
    Consulta c(m_base, "SELECT contrasena FROM servidor WHERE id = ?");
    return c.poner(id).fila() ? c.texto(0) : std::string();
}

void ServidorSqliteDao::marcarConexion(int64_t id, int64_t cuando)
{
    Consulta(m_base, "UPDATE servidor SET ultima_conexion = ? WHERE id = ?").poner(cuando).poner(id).hacer();
}

std::vector<LlaveDto> LlaveSqliteDao::listar()
{
    std::vector<LlaveDto> r;
    for (Consulta c(m_base, (std::string(kLlave) + " ORDER BY id").c_str()); c.fila();)
        r.push_back(llave(c));
    return r;
}

std::optional<LlaveDto> LlaveSqliteDao::buscar(int64_t id)
{
    Consulta c(m_base, (std::string(kLlave) + " WHERE id = ?").c_str());
    return c.poner(id).fila() ? std::optional(llave(c)) : std::nullopt;
}

int64_t LlaveSqliteDao::guardar(const LlaveDto& l, const std::string& privada)
{
    Consulta(m_base, "INSERT INTO llave(nombre, tipo, huella, publica, creada, con_frase, privada) VALUES(?, ?, ?, ?, ?, ?, ?)")
        .poner(l.nombre).poner(int64_t(l.tipo)).poner(l.huella).poner(l.publica).poner(l.creada).poner(l.conFrase)
        .poner(privada).hacer();
    return m_base.ultimoId();
}

std::string LlaveSqliteDao::privada(int64_t id)
{
    Consulta c(m_base, "SELECT privada FROM llave WHERE id = ?");
    return c.poner(id).fila() ? c.texto(0) : std::string();
}

void LlaveSqliteDao::eliminar(int64_t id) { Consulta(m_base, "DELETE FROM llave WHERE id = ?").poner(id).hacer(); }

std::vector<HuellaDto> HuellaSqliteDao::listar()
{
    std::vector<HuellaDto> r;
    for (Consulta c(m_base, (std::string(kHuella) + " ORDER BY rowid").c_str()); c.fila();)
        r.push_back(huella(c));
    return r;
}

std::optional<HuellaDto> HuellaSqliteDao::buscar(const std::string& host, int puerto)
{
    Consulta c(m_base, (std::string(kHuella) + " WHERE host = ? AND puerto = ?").c_str());
    return c.poner(host).poner(puerto).fila() ? std::optional(huella(c)) : std::nullopt;
}

void HuellaSqliteDao::guardar(const HuellaDto& h)
{
    Consulta(m_base, "INSERT OR REPLACE INTO huella(host, puerto, tipo, huella, fecha) VALUES(?, ?, ?, ?, ?)")
        .poner(h.host).poner(h.puerto).poner(h.tipo).poner(h.huella).poner(h.fecha).hacer();
}

void HuellaSqliteDao::eliminar(const std::string& host, int puerto)
{
    Consulta(m_base, "DELETE FROM huella WHERE host = ? AND puerto = ?").poner(host).poner(puerto).hacer();
}

std::vector<ComandoDto> ComandoSqliteDao::listar()
{
    std::vector<ComandoDto> r;
    for (Consulta c(m_base, "SELECT id, nombre, orden, servidor_id, ejecutar FROM comando ORDER BY id"); c.fila();)
        r.push_back({c.entero(0), c.texto(1), c.texto(2), c.entero(3), c.entero(4) != 0});
    return r;
}

int64_t ComandoSqliteDao::guardar(const ComandoDto& n)
{
    if (n.id != 0) {
        Consulta(m_base, "UPDATE comando SET nombre = ?, orden = ?, servidor_id = nullif(?, 0), ejecutar = ? WHERE id = ?")
            .poner(n.nombre).poner(n.orden).poner(n.servidorId).poner(n.ejecutar).poner(n.id).hacer();
        return n.id;
    }
    Consulta(m_base, "INSERT INTO comando(nombre, orden, servidor_id, ejecutar) VALUES(?, ?, nullif(?, 0), ?)")
        .poner(n.nombre).poner(n.orden).poner(n.servidorId).poner(n.ejecutar).hacer();
    return m_base.ultimoId();
}

void ComandoSqliteDao::eliminar(int64_t id) { Consulta(m_base, "DELETE FROM comando WHERE id = ?").poner(id).hacer(); }

PreferenciasDto PreferenciasSqliteDao::leer()
{
    PreferenciasDto p;
    for (Consulta c(m_base, "SELECT clave, valor FROM ajuste"); c.fila();) {
        const std::string clave = c.texto(0), valor = c.texto(1);
        int n = 0;
        std::from_chars(valor.data(), valor.data() + valor.size(), n);
        if (clave == "fuente")
            p.fuente = valor;
        else if (clave == "tamano")
            p.tamanoFuente = std::clamp(n, 8, 24);
        else if (clave == "esquema")
            p.esquema = std::max(n, 0);
        else if (clave == "confirmar_cierre")
            p.confirmarCierre = n != 0;
        else if (clave == "mostrar_ocultos")
            p.mostrarOcultos = n != 0;
    }
    return p;
}

void PreferenciasSqliteDao::guardar(const PreferenciasDto& p)
{
    Transaccion t(m_base);
    const auto poner = [this](const char* clave, const std::string& valor) {
        Consulta(m_base, "INSERT OR REPLACE INTO ajuste(clave, valor) VALUES(?, ?)").poner(clave).poner(valor).hacer();
    };
    poner("fuente", p.fuente);
    poner("tamano", std::to_string(int(p.tamanoFuente)));
    poner("esquema", std::to_string(p.esquema));
    poner("confirmar_cierre", p.confirmarCierre ? "1" : "0");
    poner("mostrar_ocultos", p.mostrarOcultos ? "1" : "0");
    t.confirmar();
}
