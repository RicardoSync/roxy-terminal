#pragma once

#include <memory>
#include <string>
#include <vector>

#include "controller/ajustes_controller.h"
#include "controller/edicion_controller.h"
#include "controller/huellas_controller.h"
#include "dao/servidor_dao.h"
#include "service/archivos_service.h"
#include "view/ventana.h"

class ArchivosController
{
public:
    ArchivosController(Ventana& ventana, ArchivosService& archivos, ServidorDao& servidores, HuellasController& huellas,
                       AjustesController& ajustes, AbrirArchivo abrir);
    // Abre la sección con ese servidor en el panel derecho.
    void abrir(int64_t servidorId);
    // La lista de servidores cambió.
    void refrescar();
    bool transfiriendo() const;
    // Archivos abiertos con cambios que no están en su servidor.
    std::vector<std::string> sinGuardar() const { return m_edicion.sinGuardar(); }

private:
    void preparar(PanelArchivos& panel, bool esLocal);
    SistemaArchivos* lado(bool esLocal);
    PanelArchivos& panel(bool esLocal);
    void listar(bool esLocal, const std::string& carpeta);
    void transferir(bool desdeLocal, const std::vector<std::string>& nombres);
    void encolar(Sentido sentido, const std::vector<std::string>& rutas);
    void abrirArchivo(bool esLocal, const EntradaDto& archivo);
    void permisos(bool esLocal, const std::vector<EntradaDto>& entradas);
    void pedirRuta(bool esLocal);
    void eliminar(bool esLocal, const std::vector<std::string>& nombres);
    void pedirNombre(bool esLocal, const std::string& actual);
    // Muestra el error, si lo hay, y vuelve a leer la carpeta.
    SistemaArchivos::AlTerminar alTerminar(bool esLocal);

    Ventana& m_ventana;
    ArchivosService& m_archivos;
    ServidorDao& m_servidores;
    HuellasController& m_huellas;
    AbrirArchivo m_abrir;
    EdicionController m_edicion;
    bool m_ocultos;
    int64_t m_servidor = 0; // 0: ninguno elegido
    // La última lectura pedida en cada lado: las respuestas viejas se ignoran.
    int m_pedido[2] = {0, 0};
};
