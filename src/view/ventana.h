#pragma once

#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "ui/dialog_window.h"
#include "ui/toast.h"
#include "ui/window.h"
#include "view/pagina_ajustes.h"
#include "view/pagina_archivos.h"
#include "view/pagina_comandos.h"
#include "view/pagina_huellas.h"
#include "view/pagina_llaves.h"
#include "view/pagina_servidores.h"
#include "view/pagina_terminales.h"

// La ventana: barra lateral y páginas. Solo muestra y avisa de lo que se
// pulsa; las decisiones son de los controladores.
class Ventana
{
public:
    Ventana();

    cutefish::ui::Window& window() { return m_window; }
    PaginaServidores& servidores() { return *m_servidores; }
    PaginaTerminales& terminales() { return *m_terminales; }
    PaginaArchivos& archivos() { return *m_archivos; }
    PaginaComandos& comandos() { return *m_comandos; }
    PaginaLlaves& llaves() { return *m_llaves; }
    PaginaHuellas& huellas() { return *m_huellas; }
    PaginaAjustes& ajustes() { return *m_ajustes; }

    // servidores, terminales, archivos, comandos, llaves, huellas o ajustes.
    void abrirSeccion(const std::string& id);
    const std::string& seccion() const { return m_seccion; }
    void setSesiones(int abiertas);
    // Lo largo se queda más tiempo.
    void avisar(const std::string& mensaje)
    {
        m_aviso.show(mensaje, mensaje.size() > 50 ? cutefish::ui::Toast::Long : cutefish::ui::Toast::Short);
    }
    // Para lo que guarda: si falla, lo cuenta y sigue.
    bool intentar(const std::function<void()>& que);
    // Una a la vez: si ya hay una pregunta abierta, espera su turno.
    void preguntar(const std::string& titulo, const std::string& texto, const std::string& boton,
                   std::function<void()> alAceptar, bool destructivo = true, std::function<void()> alRechazar = {});
    // Una contraseña, que no se ve al escribirla; sin valor si se cancela.
    void pedirSecreto(const std::string& titulo, const std::string& etiqueta, const std::string& boton,
                      std::function<void(std::optional<std::string>)> alResponder);
    // Aviso fijo al pie de la barra lateral.
    void setNota(const std::string& nota) { m_nota->setText(nota); }
    void mostrarDialogo(std::unique_ptr<cutefish::ui::DialogWindow> dialogo);

private:
    class Entrada;
    struct Pregunta
    {
        std::string titulo, texto, boton;
        std::function<void()> alAceptar, alRechazar;
        std::function<void(std::optional<std::string>)> alResponder; // solo si pide un secreto
        bool destructivo;
    };
    void encolar(Pregunta pregunta);
    void siguientePregunta();

    cutefish::ui::Window m_window;
    cutefish::ui::Toast m_aviso;
    std::unique_ptr<cutefish::ui::ConfirmDialog> m_pregunta;
    std::unique_ptr<cutefish::ui::DialogWindow> m_secreto;
    std::deque<Pregunta> m_preguntas; // la primera es la que se ve
    std::unique_ptr<cutefish::ui::DialogWindow> m_dialogo;
    cutefish::ui::Label* m_nota;
    PaginaServidores* m_servidores;
    PaginaTerminales* m_terminales;
    PaginaArchivos* m_archivos;
    PaginaComandos* m_comandos;
    PaginaLlaves* m_llaves;
    PaginaHuellas* m_huellas;
    PaginaAjustes* m_ajustes;
    std::map<std::string, Entrada*> m_entradas;
    std::map<std::string, cutefish::ui::View*> m_paginas;
    std::string m_seccion;
};
