#pragma once

#include <map>

#include "dao/comando_dao.h"
#include "dao/huella_dao.h"
#include "dao/llave_dao.h"
#include "dao/preferencias_dao.h"
#include "dao/servidor_dao.h"

// DAO de demostración: viven en memoria y se pierden al cerrar. Los sustituirá
// la base cifrada con las mismas interfaces.
class ServidorMemoriaDao : public ServidorDao
{
public:
    explicit ServidorMemoriaDao(bool conEjemplos = true);
    std::vector<ServidorDto> listar() override { return m_servidores; }
    std::optional<ServidorDto> buscar(int64_t id) override;
    int64_t guardar(const ServidorDto& servidor, const std::optional<std::string>& contrasena) override;
    void eliminar(int64_t id) override;
    std::string contrasena(int64_t id) override;
    void marcarConexion(int64_t id, int64_t cuando) override;

private:
    std::vector<ServidorDto> m_servidores;
    std::map<int64_t, std::string> m_contrasenas;
    int64_t m_siguiente = 1;
};

class LlaveMemoriaDao : public LlaveDao
{
public:
    explicit LlaveMemoriaDao(bool conEjemplos = true);
    std::vector<LlaveDto> listar() override { return m_llaves; }
    std::optional<LlaveDto> buscar(int64_t id) override;
    int64_t guardar(const LlaveDto& llave, const std::string& privada) override;
    std::string privada(int64_t id) override;
    void eliminar(int64_t id) override;

private:
    std::vector<LlaveDto> m_llaves;
    std::map<int64_t, std::string> m_privadas;
    int64_t m_siguiente = 1;
};

class HuellaMemoriaDao : public HuellaDao
{
public:
    explicit HuellaMemoriaDao(bool conEjemplos = true);
    std::vector<HuellaDto> listar() override { return m_huellas; }
    std::optional<HuellaDto> buscar(const std::string& host, int puerto) override;
    void guardar(const HuellaDto& huella) override;
    void eliminar(const std::string& host, int puerto) override;

private:
    std::vector<HuellaDto> m_huellas;
};

class ComandoMemoriaDao : public ComandoDao
{
public:
    explicit ComandoMemoriaDao(bool conEjemplos = true);
    std::vector<ComandoDto> listar() override { return m_comandos; }
    int64_t guardar(const ComandoDto& comando) override;
    void eliminar(int64_t id) override;

private:
    std::vector<ComandoDto> m_comandos;
    int64_t m_siguiente = 1;
};

class PreferenciasMemoriaDao : public PreferenciasDao
{
public:
    PreferenciasDto leer() override { return m_preferencias; }
    void guardar(const PreferenciasDto& preferencias) override { m_preferencias = preferencias; }

private:
    PreferenciasDto m_preferencias;
};
