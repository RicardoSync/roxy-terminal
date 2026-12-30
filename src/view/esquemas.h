#pragma once

#include <array>
#include <string>
#include <vector>

#include "ui/geometry.h"

// Los colores de una terminal: texto, fondo, cursor y la paleta de 16.
struct Esquema
{
    std::string nombre;
    cutefish::ui::Color texto;
    cutefish::ui::Color fondo;
    cutefish::ui::Color cursor;
    std::array<uint32_t, 16> paleta;
};

inline const std::vector<Esquema>& esquemas()
{
    using C = cutefish::ui::Color;
    static const std::vector<Esquema> todos = {
        {"Oscuro", C::rgb(0xE4E6EB), C::rgb(0x1B1D22), C::rgb(0x1A76FF),
         {0x2A2D34, 0xFF5C6D, 0x35BF56, 0xE5B94E, 0x4C93FF, 0xCA64AC, 0x3BB8C4, 0xC9CCD3,
          0x6B707B, 0xFF8390, 0x62D67D, 0xF4D27A, 0x7DB0FF, 0xE08BC7, 0x6AD3DD, 0xFFFFFF}},
        {"Claro", C::rgb(0x25282E), C::rgb(0xFCFCFD), C::rgb(0x1A76FF),
         {0x25282E, 0xC9293C, 0x1E7F38, 0x8A6100, 0x1257C4, 0x9A3A80, 0x0F7480, 0x9A9FA9,
          0x5D626D, 0xB01C30, 0x176B2D, 0x745100, 0x0C479F, 0x812C69, 0x0A616B, 0x25282E}},
        {"Solarized oscuro", C::rgb(0x93A1A1), C::rgb(0x002B36), C::rgb(0x93A1A1),
         {0x073642, 0xDC322F, 0x859900, 0xB58900, 0x268BD2, 0xD33682, 0x2AA198, 0xEEE8D5,
          0x586E75, 0xCB4B16, 0x9FB400, 0xD0A215, 0x5AA9E0, 0x6C71C4, 0x5CC4BC, 0xFDF6E3}},
        {"Dracula", C::rgb(0xF8F8F2), C::rgb(0x282A36), C::rgb(0xF8F8F2),
         {0x21222C, 0xFF5555, 0x50FA7B, 0xF1FA8C, 0xBD93F9, 0xFF79C6, 0x8BE9FD, 0xF8F8F2,
          0x6272A4, 0xFF6E6E, 0x69FF94, 0xFFFFA5, 0xD6ACFF, 0xFF92DF, 0xA4FFFF, 0xFFFFFF}},
    };
    return todos;
}
