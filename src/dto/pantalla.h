#pragma once

#include <compare>
#include <cstdint>
#include <vector>

// Color de una celda: -1 el normal, 0 a 15 la paleta, y con el bit 24 un RGB.
using ColorCelda = int32_t;
inline constexpr ColorCelda kColorNormal = -1;
inline constexpr ColorCelda kColorRgb = 1 << 24;

struct CeldaDto
{
    char32_t c = U' '; // 0: la segunda mitad de un carácter ancho
    ColorCelda texto = kColorNormal;
    ColorCelda fondo = kColorNormal;
    bool negrita = false;
    bool subrayada = false;
    bool invertida = false;
};

// Un sitio del texto, contando también las líneas que ya salieron por arriba.
struct PosicionDto
{
    int64_t linea = 0;
    int columna = 0;

    auto operator<=>(const PosicionDto&) const = default;
};

// Lo que se ve de una terminal, ya interpretado. La vista solo lo dibuja.
struct PantallaDto
{
    int columnas = 80;
    int filas = 24;
    std::vector<CeldaDto> celdas = std::vector<CeldaDto>(80 * 24);
    int cursorX = 0;
    int cursorY = 0;
    bool cursorVisible = true;
    bool raton = false; // el programa quiere los clics
    int64_t primera = 0; // la línea de arriba, como en PosicionDto
    int historial = 0;   // líneas guardadas por encima
    int subidas = 0;     // cuántas se ha subido; 0, al final

    const CeldaDto& en(int x, int y) const { return celdas[size_t(y) * columnas + x]; }
    CeldaDto& en(int x, int y) { return celdas[size_t(y) * columnas + x]; }
};
