#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>

struct sqlite3;
struct sqlite3_stmt;

// La carpeta de los datos dentro de la de datos del usuario. Trae la de cuando
// la aplicación se llamaba Termix; si no se puede, sigue usando aquella.
std::string carpetaDeDatos(const std::string& raiz);

struct ErrorBase : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

// La clave no es la suya, o el archivo está dañado: con cifrado no se distingue.
struct ErrorClave : ErrorBase
{
    using ErrorBase::ErrorBase;
};

// El archivo cifrado con SQLCipher (AES-256 y HMAC-SHA512). Todo en el hilo de
// la interfaz. Los fallos se lanzan como ErrorBase.
class BaseDatos
{
public:
    // Crea el archivo si no existe. La clave son 32 bytes en hexadecimal.
    BaseDatos(const std::string& archivo, const std::string& clave);
    ~BaseDatos();
    BaseDatos(const BaseDatos&) = delete;
    BaseDatos& operator=(const BaseDatos&) = delete;

    void ejecutar(const char* sql);
    int64_t ultimoId() const;

    // Una copia de todo, cifrada con contraseña. Reemplaza el archivo si existe.
    void exportar(const std::string& archivo, const std::string& contrasena);
    struct Importado
    {
        int servidores = 0;
        int llaves = 0;
        int comandos = 0;
    };
    // Añade lo de una copia que aquí no esté; no cambia ni borra nada.
    Importado importar(const std::string& archivo, const std::string& contrasena);

    static std::string claveNueva();

private:
    friend class Consulta;
    void crearTablas();
    sqlite3* m_bd = nullptr;
};

// Una orden preparada; los parámetros se ponen en orden.
class Consulta
{
public:
    Consulta(BaseDatos& base, const char* sql);
    ~Consulta();
    Consulta(const Consulta&) = delete;
    Consulta& operator=(const Consulta&) = delete;

    Consulta& poner(int64_t valor);
    // El texto tiene que durar hasta acabar.
    Consulta& poner(std::string_view valor);
    // Avanza a la siguiente fila; falso si no hay más.
    bool fila();
    void hacer();
    int64_t entero(int columna) const;
    std::string texto(int columna) const;

private:
    BaseDatos& m_base;
    sqlite3_stmt* m_orden = nullptr;
    int m_parametro = 0;
};

// Se deshace sola si no se confirma.
class Transaccion
{
public:
    explicit Transaccion(BaseDatos& base) : m_base(base) { m_base.ejecutar("BEGIN IMMEDIATE"); }
    ~Transaccion();
    void confirmar();

private:
    BaseDatos& m_base;
    bool m_hecha = false;
};
