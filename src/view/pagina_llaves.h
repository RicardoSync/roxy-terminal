#pragma once

#include <functional>
#include <vector>

#include "dto/llave.h"
#include "dto/servidor.h"
#include "ui/menu.h"
#include "view/componentes.h"

class PaginaLlaves : public cutefish::ui::Column
{
public:
    PaginaLlaves();
    void setLlaves(const std::vector<LlaveDto>& llaves);

    std::function<void()> alGenerar;
    std::function<void()> alImportar;
    std::function<void(const LlaveDto&)> alCopiar;
    std::function<void(const LlaveDto&)> alEliminar;
    // En qué servidores se puede poner, y ponerla.
    std::function<std::vector<ServidorDto>()> alPedirServidores;
    std::function<void(const LlaveDto&, int64_t servidorId)> alInstalar;

private:
    componentes::Vacio* m_vacio;
    cutefish::ui::Column* m_lista;
    cutefish::ui::Column* m_filas;
    cutefish::ui::Menu m_menu;
};
