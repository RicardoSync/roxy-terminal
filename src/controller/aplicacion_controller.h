#pragma once

#include <functional>

#include "controller/ajustes_controller.h"
#include "controller/archivos_controller.h"
#include "controller/comandos_controller.h"
#include "controller/copia_controller.h"
#include "controller/huellas_controller.h"
#include "controller/llaves_controller.h"
#include "controller/servidores_controller.h"
#include "controller/sesiones_controller.h"

// Lo que la aplicación necesita de fuera. Para pasar de la demostración a lo
// real solo cambia lo que main() pone aquí.
struct Dependencias
{
    ServidorDao& servidores;
    LlaveDao& llaves;
    HuellaDao& huellas;
    PreferenciasDao& preferencias;
    ComandoDao& comandos;
    SshService& ssh;
    ArchivosService& archivos;
    LlaveService& servicioLlaves;
    BaseDatos* base = nullptr; // para la copia de seguridad
    AbrirArchivo abrir = abrirArchivo;
};

// Crea la ventana y conecta los controladores entre sí.
class AplicacionController
{
public:
    explicit AplicacionController(const Dependencias& d);
    Ventana& ventana() { return m_ventana; }
    std::function<void()> alSalir;

private:
    void salir();
    Ventana m_ventana;
    AjustesController m_ajustes;
    HuellasController m_huellas;
    LlavesController m_llaves;
    ServidoresController m_servidores;
    ArchivosController m_archivos;
    SesionesController m_sesiones;
    ComandosController m_comandos;
    CopiaController m_copia;
};
