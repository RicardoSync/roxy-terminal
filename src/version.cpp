#include "version.h"

#include <filesystem>

#include <libssh/libssh.h>
#include <sqlite3.h>
#include <vterm.h>

namespace version {

// El nombre y el número vienen de CMakeLists.txt, que también los necesita
// para instalar.
const char* const kNombre = APP_NOMBRE;
const char* const kNumero = APP_VERSION;
const char* const kDescripcion = 
    "Conéctate a tus servidores por SSH, mueve y edita sus archivos, y guarda llaves y contraseñas cifradas. "
    "Todo en un solo lugar.";
const char* const kDesarrollador = "Ricardo Escobedo";
const char* const kLicencia = "GPL-3.0";
const char* const kWeb = "";

namespace {

std::string versionSqlcipher()
{
    sqlite3* bd = nullptr;
    std::string v;
    if (sqlite3_open(":memory:", &bd) == SQLITE_OK)
        sqlite3_exec(bd, "PRAGMA cipher_version", [](void* v, int, char** c, char**) {
            *static_cast<std::string*>(v) = c[0] ? c[0] : ""; // «4.6.1 community»
            return 0;
        }, &v, nullptr);
    sqlite3_close(bd);
    return v.substr(0, v.find(' '));
}

} // namespace

std::string logotipo()
{
    std::error_code e;
    const std::filesystem::path carpeta = std::filesystem::read_symlink("/proc/self/exe", e).parent_path();
    const std::filesystem::path instalado = carpeta.parent_path() / "share/roxy-terminal/roxy.svg";
    return std::filesystem::exists(instalado, e) ? instalado : carpeta / "recursos/roxy.svg";
}

std::vector<Biblioteca> bibliotecas()
{
    std::string ssh = ssh_version(0); // «0.11.5/openssl/zlib»
    return {{"libssh", ssh.substr(0, ssh.find('/'))},
            {"libvterm", std::to_string(VTERM_VERSION_MAJOR) + "." + std::to_string(VTERM_VERSION_MINOR) + "."
                             + std::to_string(VTERM_VERSION_PATCH)},
            {"SQLCipher", versionSqlcipher()}};
}

} // namespace version
