#pragma once

#include <memory>

#include "dao/llave_dao.h"
#include "dao/servidor_dao.h"
#include "service/conexion_ssh.h"
#include "service/ssh_service.h"

// Sesiones de verdad, con libssh: un hilo por conexión. Los DAO solo se usan
// desde el hilo de la interfaz. Al destruirse espera a los hilos: las sesiones
// tienen que haberse destruido antes.
class SshReal : public SshService
{
public:
    SshReal(ServidorDao& servidores, LlaveDao& llaves);
    std::unique_ptr<Sesion> crear(const ServidorDto& servidor) override;

private:
    friend class SesionReal;
    ServidorDao& m_servidores;
    LlaveDao& m_llaves;
    Hilos m_hilos;
};
