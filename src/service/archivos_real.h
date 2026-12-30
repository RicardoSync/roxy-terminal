#pragma once

#include <map>
#include <memory>

#include "service/archivos_service.h"
#include "service/conexion_ssh.h"

// Este equipo y los servidores por SFTP. Cada servidor tiene su conexión, con
// su hilo; se abre al usarla y se cierra tras un rato sin uso.
class ArchivosReal : public ArchivosService
{
public:
    ArchivosReal(ServidorDao& servidores, LlaveDao& llaves);
    ~ArchivosReal() override;
    SistemaArchivos& local() override;
    SistemaArchivos& remoto(int64_t servidorId) override;
    void instalarLlave(int64_t servidorId, const std::string& publica,
                       std::function<void(const std::string&, bool)> fin) override;
    int64_t encolar(TransferenciaDto transferencia) override;
    void cancelar(int64_t id) override;
    void reintentar(int64_t id) override;
    void limpiar() override;
    void quitar(int64_t id) override;
    const std::vector<TransferenciaDto>& transferencias() const override { return m_cola; }

private:
    friend class ConexionSftp;
    class Local;
    class Remoto;
    struct Marcha; // lo que comparte una transferencia con su hilo
    Remoto& servidor(int64_t id);
    void empezar(TransferenciaDto& transferencia);
    void cambio(int64_t id, const std::function<void(TransferenciaDto&)>& que);

    ServidorDao& m_servidores;
    LlaveDao& m_llaves;
    std::unique_ptr<Local> m_local;
    std::map<int64_t, std::unique_ptr<Remoto>> m_remotos;
    std::vector<TransferenciaDto> m_cola;
    std::map<int64_t, std::shared_ptr<Marcha>> m_marchas;
    int64_t m_siguiente = 1;
    // Lo que llegue de un hilo cuando esto ya no exista se descarta.
    std::shared_ptr<ArchivosReal*> m_yo;
    Hilos m_hilos;
};
