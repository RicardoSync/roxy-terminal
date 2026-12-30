#include "dao/memoria_dao.h"

#include <algorithm>
#include <ctime>

ServidorMemoriaDao::ServidorMemoriaDao(bool conEjemplos)
{
    if (!conEjemplos)
        return;
    // Direcciones reservadas para documentación: no son de nadie.
    guardar({0, "Web producción", "web.example.com", 22, "deploy", Autenticacion::Llave, 1, std::time(nullptr) - 600}, {});
    guardar({0, "Base de datos", "192.0.2.20", 2222, "admin", Autenticacion::Contrasena, 0, std::time(nullptr) - 86400}, "demo");
    guardar({0, "Servidor de casa", "casa.example.net", 22, "ricardo", Autenticacion::Llave, 1}, {});
    guardar({0, "Respaldos (sin conexión)", "198.51.100.7", 22, "root", Autenticacion::Contrasena, 0}, "demo");
}

std::optional<ServidorDto> ServidorMemoriaDao::buscar(int64_t id)
{
    const auto it = std::ranges::find(m_servidores, id, &ServidorDto::id);
    return it == m_servidores.end() ? std::nullopt : std::optional(*it);
}

int64_t ServidorMemoriaDao::guardar(const ServidorDto& servidor, const std::optional<std::string>& contrasena)
{
    ServidorDto s = servidor;
    const auto it = std::ranges::find(m_servidores, s.id, &ServidorDto::id);
    if (s.id != 0 && it != m_servidores.end()) {
        *it = s;
    } else {
        s.id = m_siguiente++;
        m_servidores.push_back(s);
    }
    if (s.autenticacion == Autenticacion::Llave)
        m_contrasenas.erase(s.id);
    else if (contrasena)
        m_contrasenas[s.id] = *contrasena;
    return s.id;
}

void ServidorMemoriaDao::eliminar(int64_t id)
{
    std::erase_if(m_servidores, [id](const ServidorDto& s) { return s.id == id; });
    m_contrasenas.erase(id);
}

std::string ServidorMemoriaDao::contrasena(int64_t id)
{
    const auto it = m_contrasenas.find(id);
    return it == m_contrasenas.end() ? std::string() : it->second;
}

void ServidorMemoriaDao::marcarConexion(int64_t id, int64_t cuando)
{
    const auto it = std::ranges::find(m_servidores, id, &ServidorDto::id);
    if (it != m_servidores.end())
        it->ultimaConexion = cuando;
}

LlaveMemoriaDao::LlaveMemoriaDao(bool conEjemplos)
{
    if (conEjemplos)
        guardar({0, "Personal", TipoLlave::Ed25519, "SHA256:DEMOpersonal0000000000000000000000000000000",
                 "ssh-ed25519 LLAVE-DE-DEMOSTRACION-NO-VALIDA Personal", "12 dic 2026", true}, {});
}

std::optional<LlaveDto> LlaveMemoriaDao::buscar(int64_t id)
{
    const auto it = std::ranges::find(m_llaves, id, &LlaveDto::id);
    return it == m_llaves.end() ? std::nullopt : std::optional(*it);
}

std::string LlaveMemoriaDao::privada(int64_t id)
{
    const auto it = m_privadas.find(id);
    return it == m_privadas.end() ? std::string() : it->second;
}

int64_t LlaveMemoriaDao::guardar(const LlaveDto& llave, const std::string& privada)
{
    m_llaves.push_back(llave);
    m_llaves.back().id = m_siguiente++;
    m_privadas[m_llaves.back().id] = privada;
    return m_llaves.back().id;
}

void LlaveMemoriaDao::eliminar(int64_t id)
{
    std::erase_if(m_llaves, [id](const LlaveDto& l) { return l.id == id; });
    m_privadas.erase(id);
}

HuellaMemoriaDao::HuellaMemoriaDao(bool conEjemplos)
{
    if (!conEjemplos)
        return;
    guardar({"web.example.com", 22, "Ed25519", "SHA256:DEMOweb.example.com:22", "3 dic 2026"});
    // No es la que da el servidor de demostración: así se ve el aviso de cambio.
    guardar({"192.0.2.20", 2222, "Ed25519", "SHA256:DEMOhuella-anterior", "20 nov 2026"});
}

std::optional<HuellaDto> HuellaMemoriaDao::buscar(const std::string& host, int puerto)
{
    for (const HuellaDto& h : m_huellas) {
        if (h.host == host && h.puerto == puerto)
            return h;
    }
    return {};
}

void HuellaMemoriaDao::guardar(const HuellaDto& huella)
{
    eliminar(huella.host, huella.puerto);
    m_huellas.push_back(huella);
}

void HuellaMemoriaDao::eliminar(const std::string& host, int puerto)
{
    std::erase_if(m_huellas, [&](const HuellaDto& h) { return h.host == host && h.puerto == puerto; });
}

ComandoMemoriaDao::ComandoMemoriaDao(bool conEjemplos)
{
    if (!conEjemplos)
        return;
    guardar({0, "Quién soy", "whoami", 0, true});
    guardar({0, "Tiempo encendido", "uptime", 0, true});
    guardar({0, "Saludar", "echo hola", 1, false});
}

int64_t ComandoMemoriaDao::guardar(const ComandoDto& comando)
{
    ComandoDto c = comando;
    const auto it = std::ranges::find(m_comandos, c.id, &ComandoDto::id);
    if (c.id != 0 && it != m_comandos.end()) {
        *it = c;
    } else {
        c.id = m_siguiente++;
        m_comandos.push_back(c);
    }
    return c.id;
}

void ComandoMemoriaDao::eliminar(int64_t id)
{
    std::erase_if(m_comandos, [id](const ComandoDto& c) { return c.id == id; });
}
