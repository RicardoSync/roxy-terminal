#include "service/llave_real.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>

#include <libssh/libssh.h>

#include "util/texto.h"

namespace {

struct Cierra
{
    void operator()(ssh_key k) const { ssh_key_free(k); }
};
using Llave = std::unique_ptr<std::remove_pointer_t<ssh_key>, Cierra>;

// Lo que se enseña de una llave; basta con su parte pública.
bool describir(ssh_key k, const std::string& nombre, LlaveDto& l)
{
    char* b64 = nullptr;
    unsigned char* resumen = nullptr;
    size_t n = 0;
    if (ssh_pki_export_pubkey_base64(k, &b64) != SSH_OK)
        return false;
    l.publica = std::string(ssh_key_type_to_char(ssh_key_type(k))) + " " + b64 + " " + nombre;
    ssh_string_free_char(b64);
    if (ssh_get_publickey_hash(k, SSH_PUBLICKEY_HASH_SHA256, &resumen, &n) != 0)
        return false;
    if (char* huella = ssh_get_fingerprint_hash(SSH_PUBLICKEY_HASH_SHA256, resumen, n)) {
        l.huella = huella;
        ssh_string_free_char(huella);
    }
    ssh_clean_pubkey_hash(&resumen);
    l.nombre = nombre;
    l.creada = texto::hoy();
    return !l.huella.empty();
}

int sinConsola(const char*, char*, size_t, int, int, void*) { return -1; }

} // namespace

LlaveCreadaDto LlaveReal::generar(const std::string& nombre, TipoLlave tipo, const std::string& frase)
{
    LlaveCreadaDto r;
    r.error = "No se pudo generar la llave.";
    ssh_key k = nullptr;
    const bool rsa = tipo == TipoLlave::Rsa4096;
    if (ssh_pki_generate(rsa ? SSH_KEYTYPE_RSA : SSH_KEYTYPE_ED25519, rsa ? 4096 : 0, &k) != SSH_OK)
        return r;
    const Llave llave(k);
    char* privada = nullptr;
    // Sin función que pida la frase: con ella, libssh cifra aunque no la haya.
    if (!describir(k, nombre, r.llave)
        || ssh_pki_export_privkey_base64_format(k, frase.empty() ? nullptr : frase.c_str(), nullptr, nullptr,
                                                &privada, SSH_FILE_FORMAT_OPENSSH) != SSH_OK)
        return r;
    r.privada = privada;
    ssh_string_free_char(privada);
    r.llave.tipo = tipo;
    r.llave.conFrase = !frase.empty();
    r.error.clear();
    return r;
}

LlaveCreadaDto LlaveReal::importar(const std::string& archivo)
{
    LlaveCreadaDto r;
    std::error_code e;
    if (!std::filesystem::is_regular_file(archivo, e) || std::filesystem::file_size(archivo, e) > 64 * 1024) {
        r.error = "Ese archivo no es una llave privada.";
        return r;
    }
    std::ifstream f(archivo, std::ios::binary);
    r.privada.assign(std::istreambuf_iterator<char>(f), {});
    if (!f && !f.eof()) {
        r.error = "No se pudo leer el archivo.";
        return r;
    }
    if (r.privada.find("PRIVATE KEY-----") == std::string::npos) {
        r.error = archivo.ends_with(".pub") ? "Esa es la llave pública. Elige el archivo sin «.pub»."
                                            : "Ese archivo no es una llave privada.";
        return r;
    }
    ssh_key k = nullptr;
    if (ssh_pki_import_privkey_base64(r.privada.c_str(), nullptr, sinConsola, nullptr, &k) != SSH_OK) {
        // Con frase: la parte pública va sin cifrar en el formato de OpenSSH,
        // o en el archivo .pub de al lado.
        r.llave.conFrase = true;
        if (ssh_pki_import_pubkey_file(archivo.c_str(), &k) != SSH_OK
            && ssh_pki_import_pubkey_file((archivo + ".pub").c_str(), &k) != SSH_OK) {
            r.error = "No se pudo abrir la llave. Si tiene frase de paso, deja al lado su archivo «.pub».";
            return r;
        }
    }
    const Llave llave(k);
    switch (ssh_key_type(k)) {
    case SSH_KEYTYPE_ED25519: r.llave.tipo = TipoLlave::Ed25519; break;
    case SSH_KEYTYPE_RSA: r.llave.tipo = TipoLlave::Rsa; break;
    case SSH_KEYTYPE_ECDSA_P256:
    case SSH_KEYTYPE_ECDSA_P384:
    case SSH_KEYTYPE_ECDSA_P521: r.llave.tipo = TipoLlave::Ecdsa; break;
    default: r.error = "Ese tipo de llave no se admite. Usa Ed25519, RSA o ECDSA."; return r;
    }
    if (!describir(k, ruta::nombre(archivo), r.llave))
        r.error = "No se pudo leer la llave.";
    return r;
}
