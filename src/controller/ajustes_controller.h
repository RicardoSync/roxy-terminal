#pragma once

#include <functional>

#include "dao/preferencias_dao.h"
#include "view/ventana.h"

class AjustesController
{
public:
    AjustesController(Ventana& ventana, PreferenciasDao& preferencias);
    PreferenciasDto preferencias() { return m_preferencias.leer(); }
    // Las que se cambian fuera de su página.
    void setMostrarOcultos(bool mostrar);
    std::function<void(const PreferenciasDto&)> alCambiar;

private:
    Ventana& m_ventana;
    PreferenciasDao& m_preferencias;
};
