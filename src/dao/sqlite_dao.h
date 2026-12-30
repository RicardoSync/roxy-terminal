#pragma once

#include "dao/base_datos.h"
#include "dao/comando_dao.h"
#include "dao/huella_dao.h"
#include "dao/llave_dao.h"
#include "dao/preferencias_dao.h"
#include "dao/servidor_dao.h"

// Los DAO sobre la base cifrada.
class ServidorSqliteDao : public ServidorDao
{
public:
    explicit ServidorSqliteDao(BaseDatos& base) : m_base(base) {}
    std::vector<ServidorDto> listar() override;
    std::optional<ServidorDto> buscar(int64_t id) override;
    int64_t guardar(const ServidorDto& servidor, const std::optional<std::string>& contrasena) override;
    void eliminar(int64_t id) override;
    std::string contrasena(int64_t id) override;
    void marcarConexion(int64_t id, int64_t cuando) override;

private:
    BaseDatos& m_base;
};

class LlaveSqliteDao : public LlaveDao
{
public:
    explicit LlaveSqliteDao(BaseDatos& base) : m_base(base) {}
    std::vector<LlaveDto> listar() override;
    std::optional<LlaveDto> buscar(int64_t id) override;
    int64_t guardar(const LlaveDto& llave, const std::string& privada) override;
    std::string privada(int64_t id) override;
    void eliminar(int64_t id) override;

private:
    BaseDatos& m_base;
};

class HuellaSqliteDao : public HuellaDao
{
public:
    explicit HuellaSqliteDao(BaseDatos& base) : m_base(base) {}
    std::vector<HuellaDto> listar() override;
    std::optional<HuellaDto> buscar(const std::string& host, int puerto) override;
    void guardar(const HuellaDto& huella) override;
    void eliminar(const std::string& host, int puerto) override;

private:
    BaseDatos& m_base;
};

class ComandoSqliteDao : public ComandoDao
{
public:
    explicit ComandoSqliteDao(BaseDatos& base) : m_base(base) {}
    std::vector<ComandoDto> listar() override;
    int64_t guardar(const ComandoDto& comando) override;
    void eliminar(int64_t id) override;

private:
    BaseDatos& m_base;
};

class PreferenciasSqliteDao : public PreferenciasDao
{
public:
    explicit PreferenciasSqliteDao(BaseDatos& base) : m_base(base) {}
    PreferenciasDto leer() override;
    void guardar(const PreferenciasDto& preferencias) override;

private:
    BaseDatos& m_base;
};
