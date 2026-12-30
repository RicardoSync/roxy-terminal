#pragma once

#include <map>
#include <memory>

#include "base/timer.h"
#include "service/archivos_service.h"

// Dos árboles inventados, en memoria: no lee ni escribe archivos de verdad.
class ArchivosDemo : public ArchivosService
{
public:
    ArchivosDemo();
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
    class Arbol;
    void avanzar();

    std::unique_ptr<Arbol> m_local;
    std::map<int64_t, std::unique_ptr<Arbol>> m_remotos;
    std::vector<TransferenciaDto> m_cola;
    int64_t m_siguiente = 1;
    cutefish::base::Timer m_reloj;

public:
    ~ArchivosDemo() override;
};
