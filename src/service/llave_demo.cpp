#include "service/llave_demo.h"

#include "util/texto.h"

LlaveCreadaDto LlaveDemo::generar(const std::string& nombre, TipoLlave tipo, const std::string& frase)
{
    LlaveCreadaDto r;
    r.llave.nombre = nombre;
    r.llave.tipo = tipo;
    r.llave.huella = "SHA256:DEMO-" + nombre;
    r.llave.publica = std::string(tipo == TipoLlave::Ed25519 ? "ssh-ed25519" : "ssh-rsa")
        + " LLAVE-DE-DEMOSTRACION-NO-VALIDA " + nombre;
    r.llave.creada = texto::hoy();
    r.llave.conFrase = !frase.empty();
    return r;
}

LlaveCreadaDto LlaveDemo::importar(const std::string& archivo)
{
    return generar(ruta::nombre(archivo), TipoLlave::Ed25519, {});
}
