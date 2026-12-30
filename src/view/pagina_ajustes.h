#pragma once

#include <functional>
#include <string>
#include <vector>

#include "dto/preferencias.h"
#include "ui/combo_box.h"
#include "ui/slider.h"
#include "ui/switch.h"
#include "view/componentes.h"
#include "view/vista_terminal.h"

class PaginaAjustes : public cutefish::ui::Column
{
public:
    PaginaAjustes();
    void setPreferencias(const PreferenciasDto& preferencias);
    std::function<void(const PreferenciasDto&)> alCambiar;
    void setCopiaDisponible(bool si);
    std::function<void()> alAcerca;
    std::function<void()> alExportar;
    std::function<void()> alImportar;

private:
    void cambiar();
    void mostrar();

    PreferenciasDto m_preferencias;
    std::vector<std::string> m_fuentes; // la primera, vacía: la del sistema
    cutefish::ui::ComboBox* m_fuente;
    cutefish::ui::Slider* m_tamano;
    cutefish::ui::Label* m_cuanto;
    cutefish::ui::ComboBox* m_esquema;
    cutefish::ui::Switch* m_confirmar;
    VistaTerminal* m_muestra;
    cutefish::ui::DialogButton* m_exportar;
    cutefish::ui::DialogButton* m_importar;
};
