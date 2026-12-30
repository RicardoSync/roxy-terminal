#pragma once

#include "controller/sesiones_controller.h"
#include "dao/comando_dao.h"
#include "dao/servidor_dao.h"
#include "view/ventana.h"

// Los comandos guardados: su página y el menú de las terminales.
class ComandosController
{
public:
    ComandosController(Ventana& ventana, ComandoDao& comandos, ServidorDao& servidores, SesionesController& sesiones);
    void refrescar();

private:
    void editar(const ComandoDto& comando);
    void enviar(const ComandoDto& comando);

    Ventana& m_ventana;
    ComandoDao& m_comandos;
    ServidorDao& m_servidores;
    SesionesController& m_sesiones;
};
