#include "controller/ajustes_controller.h"

AjustesController::AjustesController(Ventana& ventana, PreferenciasDao& preferencias)
    : m_ventana(ventana)
    , m_preferencias(preferencias)
{
    ventana.ajustes().setPreferencias(preferencias.leer());
    ventana.ajustes().alCambiar = [this, &ventana](const PreferenciasDto& p) {
        ventana.intentar([&] { m_preferencias.guardar(p); });
        if (alCambiar)
            alCambiar(p);
    };
}

void AjustesController::setMostrarOcultos(bool mostrar)
{
    m_ventana.intentar([&] {
        PreferenciasDto p = m_preferencias.leer();
        p.mostrarOcultos = mostrar;
        m_preferencias.guardar(p);
        m_ventana.ajustes().setPreferencias(p);
    });
}
