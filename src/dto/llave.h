#pragma once

#include <cstdint>
#include <string>

// Se generan las dos primeras; las otras solo llegan importadas.
enum class TipoLlave { Ed25519, Rsa4096, Rsa, Ecdsa };

inline const char* nombreTipo(TipoLlave t) 
{
    switch (t) {
    case TipoLlave::Ed25519: return "Ed25519";
    case TipoLlave::Rsa4096: return "RSA 4096";
    case TipoLlave::Rsa: return "RSA";
    case TipoLlave::Ecdsa: return "ECDSA";
    }
    return "";
}

// La parte privada nunca sale del DAO hacia la interfaz.
struct LlaveDto
{
    int64_t id = 0;
    std::string nombre;
    TipoLlave tipo = TipoLlave::Ed25519;
    std::string huella;
    std::string publica;
    std::string creada;
    bool conFrase = false;
};
