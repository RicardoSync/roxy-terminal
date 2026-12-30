#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/file_watcher.h"
#include "base/timer.h"
#include "dao/servidor_dao.h"
#include "service/abridor.h"
#include "service/archivos_service.h"
#include "view/ventana.h"

// Abrir un archivo de un servidor con una aplicación de aquí: se baja a una
// carpeta temporal, solo del usuario, y se sube cada vez que se guarda. Las
// copias se borran al salir.
class EdicionController
{
public:
    EdicionController(Ventana& ventana, ArchivosService& archivos, ServidorDao& servidores, AbrirArchivo abrir);
    ~EdicionController();
    // `visto` es el archivo tal como está ahora en el servidor.
    void abrir(int64_t servidorId, const std::string& remota, const EntradaDto& visto);
    // Acabó una transferencia, sea de aquí o no.
    void acabo(const TransferenciaDto& transferencia);
    // Los que tienen cambios que aún no están en el servidor.
    std::vector<std::string> sinGuardar() const;

private:
    struct Marca // para notar que un archivo de aquí cambió
    {
        int64_t segundos = 0, nanos = 0;
        uint64_t tamano = 0, inodo = 0;
        bool operator==(const Marca&) const = default;
    };
    struct Edicion
    {
        int64_t servidorId = 0;
        std::string remota, carpeta, local;
        int64_t cuando = 0; // el del servidor, la última vez que se miró
        uint64_t tamano = 0;
        Marca guardada; // la versión de aquí que está en el servidor
        Marca enviada;  // la que se está subiendo
        int64_t transferencia = 0;
        bool lista = false;   // ya se bajó
        bool ocupada = false; // bajando, mirando el servidor o subiendo
        cutefish::base::FileWatch vigia;
        cutefish::base::Timer espera; // los editores escriben en varios pasos
    };
    static std::optional<Marca> marcar(const std::string& archivo);
    void bajar(Edicion& e);
    void lanzar(const Edicion& e);
    void comprobar(Edicion& e);
    void subir(Edicion& e);
    // Cómo está en el servidor.
    void mirar(const Edicion& e, std::function<void(const std::string& error, const std::optional<EntradaDto>&)> fin);
    std::string servidor(const Edicion& e) const;

    Ventana& m_ventana;
    ArchivosService& m_archivos;
    ServidorDao& m_servidores;
    AbrirArchivo m_abrir;
    std::vector<std::unique_ptr<Edicion>> m_ediciones;
};
