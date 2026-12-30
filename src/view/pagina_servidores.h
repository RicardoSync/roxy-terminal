#pragma once

#include <functional>
#include <vector>

#include "dto/servidor.h"
#include "ui/menu.h"
#include "ui/search_field.h"
#include "view/bienvenida.h"
#include "view/componentes.h"

class PaginaServidores : public cutefish::ui::Column
{
public:
    PaginaServidores();
    void setServidores(std::vector<ServidorDto> servidores);
    void enfocarBuscador() { m_buscador->setFocus(); }

    std::function<void()> alNuevo;
    std::function<void(int64_t id)> alConectar;
    std::function<void(int64_t id)> alArchivos;
    std::function<void(int64_t id)> alEditar;
    std::function<void(int64_t id)> alDuplicar;
    std::function<void(int64_t id)> alEliminar;

private:
    void mostrar();
    void prepararMenu(int64_t id);

    std::vector<ServidorDto> m_servidores;
    cutefish::ui::SearchField* m_buscador;
    cutefish::ui::Row* m_cabecera;
    Bienvenida* m_bienvenida;
    componentes::Vacio* m_vacio;
    cutefish::ui::Column* m_lista;
    componentes::Rejilla* m_rejilla;
    cutefish::ui::Menu m_menu;
};
