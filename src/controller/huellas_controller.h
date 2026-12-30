#pragma once

#include <functional>

#include "dao/huella_dao.h"
#include "view/ventana.h"

// Los servidores conocidos, y la decisión de confiar en la identidad de uno.
class HuellasController
{
public:
    HuellasController(Ventana& ventana, HuellaDao& huellas);
    void refrescar();
    // Pregunta solo si es nueva o distinta de la guardada.
    void comprobar(const HuellaDto& huella, std::function<void(bool aceptada)> responder);

private:
    Ventana& m_ventana;
    HuellaDao& m_huellas;
};
