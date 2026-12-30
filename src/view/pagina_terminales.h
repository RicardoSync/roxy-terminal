#pragma once

#include <functional>
#include <string>
#include <vector>

#include "dto/comando.h"
#include "dto/sesion.h"
#include "ui/menu.h"
#include "ui/progress_bar.h"
#include "ui/window_tab_bar.h"
#include "view/componentes.h"
#include "view/vista_terminal.h"

// Una terminal y, encima, el aviso de que conecta, falló o terminó.
class VistaSesion : public cutefish::ui::View
{
public:
    explicit VistaSesion(const std::string& servidor);
    VistaTerminal& terminal() { return *m_terminal; }
    void setEstado(const EstadoSesionDto& estado);
    std::function<void()> alReconectar;
    std::function<void()> alCerrar;

protected:
    void layout() override;

private:
    class Aviso;
    std::string m_servidor;
    VistaTerminal* m_terminal;
    Aviso* m_aviso;
    cutefish::ui::Menu m_menu;
};

// Las sesiones abiertas, en pestañas.
class PaginaTerminales : public cutefish::ui::Column
{
public:
    PaginaTerminales();
    VistaSesion& anadir(int id, const std::string& titulo);
    void quitar(int id);
    void elegir(int id);
    int actual() const; // 0 si no hay ninguna
    void siguiente(int paso);

    std::function<void(int id)> alCerrar;
    std::function<void()> alVerServidores;
    // Los comandos para la sesión que se ve, elegir uno, o ir a cambiarlos.
    std::function<std::vector<ComandoDto>()> alPedirComandos;
    std::function<void(const ComandoDto&)> alComando;
    std::function<void()> alVerComandos;
    void abrirComandos();

private:
    struct Pestana
    {
        int id;
        VistaSesion* vista;
    };
    void mostrar(int indice);

    std::vector<Pestana> m_pestanas;
    cutefish::ui::Row* m_arriba;
    cutefish::ui::WindowTabBar* m_barra;
    componentes::BotonIcono* m_comandos;
    cutefish::ui::Menu m_menuComandos;
    cutefish::ui::View* m_contenido;
    componentes::Vacio* m_vacio;
};
