#pragma once

#include <functional>
#include <string>
#include <vector>

#include "dto/comando.h"
#include "view/componentes.h"

class PaginaComandos : public cutefish::ui::Column
{
public:
    struct Fila
    {
        ComandoDto comando;
        std::string donde; // en qué servidores
    };
    PaginaComandos();
    void setComandos(const std::vector<Fila>& filas);

    std::function<void()> alNuevo;
    std::function<void(const ComandoDto&)> alEnviar;
    std::function<void(const ComandoDto&)> alEditar;
    std::function<void(const ComandoDto&)> alEliminar;

private:
    componentes::Vacio* m_vacio;
    cutefish::ui::Column* m_lista;
    cutefish::ui::Column* m_filas;
};
