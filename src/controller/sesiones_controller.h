#pragma once

#include <functional>
#include <map>
#include <memory>

#include "controller/ajustes_controller.h"
#include "controller/huellas_controller.h"
#include "dao/servidor_dao.h"
#include "service/ssh_service.h"
#include "view/ventana.h"

// Las terminales abiertas: une cada sesión con su pestaña.
class SesionesController
{
public:
    SesionesController(Ventana& ventana, SshService& ssh, ServidorDao& servidores, HuellasController& huellas,
                       AjustesController& ajustes);
    void abrir(const ServidorDto& servidor);
    // Pregunta antes si sigue conectada y así se pidió en los ajustes.
    void cerrar(int id);
    void cerrarActual();
    int conectadas() const;
    // El de la pestaña que se ve, si está conectada; si no, 0.
    int64_t servidorActual() const;
    // Lo escribe en esa pestaña, como al pegar.
    void enviar(const std::string& texto, bool intro);

    // Se entró en un servidor: cambia su última conexión.
    std::function<void()> alConectar;

private:
    struct Abierta
    {
        ServidorDto servidor;
        VistaSesion* vista = nullptr;
        FaseSesion fase = FaseSesion::Conectando;
        // El último: al destruirse no debe avisar a nada de lo anterior.
        std::unique_ptr<Sesion> sesion;
    };
    void quitar(int id);
    void contar();

    Ventana& m_ventana;
    SshService& m_ssh;
    ServidorDao& m_servidores;
    HuellasController& m_huellas;
    AjustesController& m_ajustes;
    std::map<int, Abierta> m_abiertas;
    int m_siguiente = 1;
};
