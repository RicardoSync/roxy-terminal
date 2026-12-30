#pragma once

#include <functional>
#include <vector>

#include "dto/huella.h"
#include "view/componentes.h"

class PaginaHuellas : public cutefish::ui::Column
{
public:
    PaginaHuellas();
    void setHuellas(const std::vector<HuellaDto>& huellas);
    std::function<void(const HuellaDto&)> alEliminar;

private:
    componentes::Vacio* m_vacio;
    cutefish::ui::Column* m_lista;
    cutefish::ui::Column* m_filas;
};
