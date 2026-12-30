#include "service/ssh_demo.h"

#include <cctype>
#include <chrono>

#include "base/timer.h"
#include "service/sesion_base.h"
#include "util/texto.h"

using namespace std::chrono_literals;

namespace {

class SesionDemo : public SesionBase
{
public:
    explicit SesionDemo(ServidorDto servidor)
        : m_servidor(std::move(servidor))
    {
        m_espera.setSingleShot(true);
    }

    void conectar() override
    {
        estado(FaseSesion::Conectando, "Conectando con " + m_servidor.host + "…");
        m_espera.onTimeout = [this] {
            if (m_servidor.host == "198.51.100.7") {
                estado(FaseSesion::Error, "El servidor no responde. Revisa la dirección, el puerto y tu conexión.");
                return;
            }
            const HuellaDto h {m_servidor.host, m_servidor.puerto, "Ed25519",
                               "SHA256:DEMO" + m_servidor.host + ":" + std::to_string(m_servidor.puerto),
                               texto::hoy()};
            // La respuesta puede llegar con la sesión ya cerrada.
            if (alPedirHuella)
                alPedirHuella(h, [this, viva = std::weak_ptr<int>(m_viva)](bool si) {
                    if (viva.expired())
                        return;
                    if (si)
                        entrar();
                    else
                        estado(FaseSesion::Error, "Conexión cancelada: no se aceptó la identidad del servidor.");
                });
        };
        m_espera.start(700ms);
    }

protected:
    void enviar(const std::string& bytes) override
    {
        if (!m_dentro)
            return;
        for (size_t i = 0; i < bytes.size(); ++i) {
            const char c = bytes[i];
            if (c == '\033') { // las flechas y demás: aquí no hacen nada
                while (i + 1 < bytes.size() && !std::isalpha(static_cast<unsigned char>(bytes[i + 1])) && bytes[i + 1] != '~')
                    ++i;
                ++i;
            } else if (c == '\r') {
                poner("\r\n");
                ejecutar(texto::recortar(m_linea));
                m_linea.clear();
                if (!m_dentro)
                    return;
                indicador();
            } else if (c == 0x7F) {
                if (!m_linea.empty()) {
                    while (!m_linea.empty() && (m_linea.back() & 0xC0) == 0x80)
                        m_linea.pop_back();
                    m_linea.pop_back();
                    poner("\b \b");
                }
            } else if (c == 3) {
                m_linea.clear();
                poner("^C\r\n");
                indicador();
            } else if (c == 4) {
                salir();
                return;
            } else if (static_cast<unsigned char>(c) >= ' ') {
                size_t fin = i + 1;
                while (fin < bytes.size() && (bytes[fin] & 0xC0) == 0x80)
                    ++fin;
                m_linea += bytes.substr(i, fin - i);
                poner(bytes.substr(i, fin - i));
                i = fin - 1;
            }
        }
        avisar();
    }

private:
    void entrar()
    {
        m_dentro = true;
        m_linea.clear();
        reiniciar();
        poner("\033[33mSesión de demostración: no hay ningún servidor detrás.\033[0m\r\n"
              "Escribe \033[1mayuda\033[0m para ver las órdenes simuladas.\r\n\r\n");
        indicador();
        estado(FaseSesion::Conectada, {});
        avisar();
    }
    void salir()
    {
        poner("\r\nSesión cerrada.\r\n");
        m_dentro = false;
        apagar();
        avisar();
        estado(FaseSesion::Desconectada, "La sesión terminó.");
    }
    void indicador()
    {
        poner("\033[1;32m" + m_servidor.usuario + "@" + m_servidor.host + "\033[0m:\033[1;34m~\033[0m$ ");
    }
    void poner(const std::string& s) { m_emulador.recibir(s); }

    void ejecutar(const std::string& orden)
    {
        if (orden.empty())
            return;
        if (orden == "ayuda" || orden == "help")
            poner("ls  whoami  uname  uptime  colores  echo TEXTO  clear  exit\r\n");
        else if (orden == "ls")
            poner("\033[1;34mrespaldos\033[0m  \033[1;34mwww\033[0m  \033[1;32mdesplegar.sh\033[0m  notas.txt\r\n");
        else if (orden == "whoami")
            poner(m_servidor.usuario + "\r\n");
        else if (orden == "uname")
            poner("Linux (demostración)\r\n");
        else if (orden == "uptime")
            poner(" 14:05:12 up 42 days,  3:17,  1 user,  load average: 0.08, 0.03, 0.01\r\n");
        else if (orden == "colores") {
            for (int base : {40, 100}) {
                for (int i = 0; i < 8; ++i)
                    poner("\033[" + std::to_string(base + i) + "m    ");
                poner("\033[0m\r\n");
            }
        } else if (orden.starts_with("echo "))
            poner(orden.substr(5) + "\r\n");
        else if (orden == "clear")
            poner("\033[H\033[2J");
        else if (orden == "exit")
            salir();
        else
            poner("\033[31mdemo:\033[0m «" + orden + "» no está simulada\r\n");
    }

    ServidorDto m_servidor;
    std::string m_linea;
    bool m_dentro = false;
    cutefish::base::Timer m_espera;
    std::shared_ptr<int> m_viva = std::make_shared<int>(0);
};

} // namespace

std::unique_ptr<Sesion> SshDemo::crear(const ServidorDto& servidor) { return std::make_unique<SesionDemo>(servidor); }
