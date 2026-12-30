#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct EntradaDto
{
    std::string nombre;
    bool carpeta = false;
    uint64_t tamano = 0;
    std::string modificado;
    std::string permisos;
    bool enlace = false; // simbólico; `carpeta` y `tamano` son de a donde lleva
    int64_t cuando = 0;  // 0 si no se sabe
    uint32_t modo = 0;   // los permisos, como en chmod
};

struct ListadoDto
{
    std::string error; // vacío si se pudo leer
    std::vector<EntradaDto> entradas;
    std::string carpeta; // la ruta completa, si no era la pedida
};

enum class Sentido { Subida, Bajada };
enum class FaseTransferencia { EnCola, Activa, Lista, Cancelada, Fallida };

struct TransferenciaDto
{
    int64_t id = 0;
    Sentido sentido = Sentido::Subida;
    int64_t servidorId = 0;
    std::string servidor;
    std::string origen;  // ruta completa
    std::string destino; // ruta completa
    uint64_t total = 0;
    uint64_t hechos = 0;
    FaseTransferencia fase = FaseTransferencia::EnCola;
    std::string error;
};
