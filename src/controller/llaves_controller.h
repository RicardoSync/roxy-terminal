#pragma once

#include <memory>

#include "dao/llave_dao.h"
#include "dao/servidor_dao.h"
#include "service/archivos_service.h"
#include "service/llave_service.h"
#include "ui/file_chooser.h"
#include "view/ventana.h"

class LlavesController
{
public:
    LlavesController(Ventana& ventana, LlaveDao& llaves, ServidorDao& servidores, LlaveService& servicio,
                     ArchivosService& archivos);
    // Cambió cómo se entra en un servidor.
    std::function<void()> alCambiar;
    void refrescar();


private:
    void eliminar(const LlaveDto& llave);
    void instalar(const LlaveDto& llave, int64_t servidorId);
    std::string guardar(const LlaveCreadaDto& creada);
    Ventana& m_ventana;
    LlaveDao& m_llaves;
    ServidorDao& m_servidores;
    LlaveService& m_servicio;
    ArchivosService& m_archivos;
    cutefish::ui::FileChooser m_archivo;
};
