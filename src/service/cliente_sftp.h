#pragma once

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <libssh/sftp.h>

#include "dto/archivo.h"

// Un error de un archivo o carpeta: la conexión sigue sirviendo.
struct ErrorArchivo : std::runtime_error
{
    using std::runtime_error::runtime_error;
};
// Se perdió la conexión: ya no sirve.
struct ErrorConexion : std::runtime_error
{
    using std::runtime_error::runtime_error;
};
struct TransferenciaCancelada
{
};

// Las operaciones sobre un servidor, con una sesión de libssh ya abierta y con
// bloqueo. Todo en el hilo de la conexión.
class ClienteSftp
{
public:
    explicit ClienteSftp(ssh_session sesion);
    ~ClienteSftp();
    ClienteSftp(const ClienteSftp&) = delete;
    ClienteSftp& operator=(const ClienteSftp&) = delete;

    // Falso si el servidor cerró.
    bool atender();

    ListadoDto listar(const std::string& carpeta);
    void crearCarpeta(const std::string& ruta);
    void renombrar(const std::string& de, const std::string& a);
    // Con todo lo que tenga dentro; de un enlace, solo el enlace.
    void eliminar(const std::string& ruta);
    void cambiarPermisos(const std::string& ruta, uint32_t modo, bool dentro);

    // Añade una llave pública a las que el usuario puede usar para entrar.
    // Falso si ya estaba.
    bool autorizar(const std::string& publica);

    struct Avance
    {
        std::function<void(uint64_t total)> total;
        // Tras cada trozo; puede lanzar TransferenciaCancelada.
        std::function<void(uint64_t mas)> hecho;
        // Si alguien espera otra operación, y el momento de hacerla. libssh no
        // encuentra una respuesta que ya recogió otra llamada: antes de la
        // pausa no puede quedar nada en camino.
        std::function<bool()> esperan;
        std::function<void()> pausa;
    };
    // Archivos o carpetas enteras. Un archivo solo aparece con su nombre
    // cuando está completo.
    void subir(const std::string& local, const std::string& remoto, const Avance& avance);
    void bajar(const std::string& remoto, const std::string& local, const Avance& avance);

private:
    struct CierraAtributos
    {
        void operator()(sftp_attributes a) const { sftp_attributes_free(a); }
    };
    using Atributos = std::unique_ptr<std::remove_pointer_t<sftp_attributes>, CierraAtributos>;
    struct CierraArchivo
    {
        void operator()(sftp_file f) const { sftp_close(f); }
    };
    using Archivo = std::unique_ptr<std::remove_pointer_t<sftp_file>, CierraArchivo>;
    struct Paso // una cosa que copiar
    {
        std::string de, a;
        uint32_t modo = 0;
        uint64_t tamano = 0;
        bool carpeta = false;
    };

    [[noreturn]] void fallar(const std::string& que) const;
    std::vector<Atributos> leerCarpeta(const std::string& ruta);
    // Nada si no existe.
    Atributos mirar(const std::string& ruta, bool seguirEnlaces);
    std::string completa(const std::string& ruta);
    void subirArchivo(const Paso& p, const Avance& avance);
    void bajarArchivo(const Paso& p, const Avance& avance);

    ssh_session m_s;
    sftp_session m_sftp = nullptr;
    size_t m_lectura = 32 * 1024;
    size_t m_escritura = 32 * 1024;
};
