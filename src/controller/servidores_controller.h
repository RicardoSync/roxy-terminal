#pragma once

#include <functional>

#include "dao/llave_dao.h"
#include "dao/servidor_dao.h"
#include "view/ventana.h"

class ServidoresController
{
public:
    ServidoresController(Ventana& ventana, ServidorDao& servidores, LlaveDao& llaves);
    void refrescar();
    void editar(const ServidorDto& servidor);

    std::function<void(const ServidorDto&)> alConectar;
    std::function<void(int64_t id)> alArchivos;
    // Se creó, cambió o eliminó alguno.
    std::function<void()> alCambiar;

private:
    void cambio();
    Ventana& m_ventana;
    ServidorDao& m_servidores;
    LlaveDao& m_llaves;
};
