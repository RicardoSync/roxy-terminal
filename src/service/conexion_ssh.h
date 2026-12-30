#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include <libssh/libssh.h>

#include "dao/llave_dao.h"
#include "dao/servidor_dao.h"
#include "dto/huella.h"

// Lo que comparten la interfaz y el hilo de una conexión.
struct Enlace
{
    Enlace();
    virtual ~Enlace();
    Enlace(const Enlace&) = delete;
    Enlace& operator=(const Enlace&) = delete;

    void despertar() const;
    // Corta donde esté, también si espera a la red.
    void cancelar();
    void responder(std::optional<std::string> valor);

    const int aviso;
    std::atomic<bool> cancelado = false;
    std::mutex mutex; // para todo lo de abajo, y lo que añadan las derivadas
    // Lo que contestó el usuario a la última pregunta.
    bool respondida = false;
    std::optional<std::string> respuesta;
    int corte = -1; // el descriptor que se corta al cancelar, si se usa con bloqueo
};

// Con qué entrar. Se reúne en el hilo de la interfaz, que es el de los DAO.
struct DatosConexion
{
    ServidorDto servidor;
    std::string contrasena;
    std::string privada;
    bool conFrase = false;

    static DatosConexion leer(const ServidorDto& servidor, ServidorDao& servidores, LlaveDao& llaves);
};

// Lo que hace el hilo hasta tener la sesión abierta. Con libssh sin bloqueo,
// para poder cancelar siempre.
class ConexionSsh
{
public:
    ConexionSsh(DatosConexion datos, std::shared_ptr<Enlace> enlace);
    virtual ~ConexionSsh();

protected:
    using Reloj = std::chrono::steady_clock;
    struct Fallo
    {
        std::string mensaje;
    };
    struct Cancelada
    {
    };

    // Red, cifrado, identidad y autenticación. Lanza Fallo o Cancelada.
    void establecer();
    ssh_session sesion() const { return m_s.get(); }
    // Duerme hasta que pase algo en la red o lo pida la interfaz.
    void esperar(int fd, short eventos, Reloj::duration maximo);
    short escrituraPendiente() const;
    // Repite una llamada de libssh mientras conteste que aún no acabó.
    int paso(const std::function<int()>& llamada, int otraVez = SSH_AGAIN);

    // Llegan desde el hilo: hay que pasarlas a la interfaz, que contesta con
    // Enlace::responder().
    virtual void contar(const std::string& mensaje) = 0;
    virtual void pedirHuella(const HuellaDto& huella) = 0;
    virtual void pedirSecreto(const std::string& pregunta) = 0;

private:
    struct CierraSesion
    {
        void operator()(ssh_session s) const;
    };

    std::optional<std::string> respuesta(const std::function<void()>& preguntar);
    std::string secreto(const std::string& pregunta);
    int abrirRed();
    void cifrar(int fd);
    void identificar();
    void entrar();
    int conLlave();
    int conContrasena();
    int conPreguntas();

    DatosConexion m_d;
    std::shared_ptr<Enlace> m_e;
    std::unique_ptr<std::remove_pointer_t<ssh_session>, CierraSesion> m_s;
};

// Los hilos de las conexiones: al destruirse los espera a todos.
class Hilos
{
public:
    Hilos();
    ~Hilos();
    void lanzar(std::function<void()> trabajo);

private:
    struct Hilo
    {
        std::thread hilo;
        std::shared_ptr<std::atomic<bool>> acabado;
    };
    std::vector<Hilo> m_hilos;
};
