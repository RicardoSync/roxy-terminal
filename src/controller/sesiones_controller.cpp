#include "controller/sesiones_controller.h"

#include <algorithm>
#include <ctime>

#include "util/texto.h"

SesionesController::SesionesController(Ventana& ventana, SshService& ssh, ServidorDao& servidores,
                                       HuellasController& huellas, AjustesController& ajustes)
    : m_ventana(ventana)
    , m_ssh(ssh)
    , m_servidores(servidores)
    , m_huellas(huellas)
    , m_ajustes(ajustes)
{
    ventana.terminales().alCerrar = [this](int id) { cerrar(id); };
    ventana.terminales().alVerServidores = [this] { m_ventana.abrirSeccion("servidores"); };
    ajustes.alCambiar = [this](const PreferenciasDto& p) {
        for (auto& [id, a] : m_abiertas)
            a.vista->terminal().setPreferencias(p);
    };
}

void SesionesController::abrir(const ServidorDto& servidor)
{
    const int id = m_siguiente++;
    // Primero la sección: una terminal oculta no puede tomar el foco.
    m_ventana.abrirSeccion("terminales");
    Abierta& a = m_abiertas[id];
    a.servidor = servidor;
    a.vista = &m_ventana.terminales().anadir(id, servidor.nombre());
    a.sesion = m_ssh.crear(servidor);
    a.vista->terminal().setPreferencias(m_ajustes.preferencias());

    Sesion& s = *a.sesion;
    VistaSesion& v = *a.vista;
    s.alCambiarPantalla = [&v](const PantallaDto& p) { v.terminal().setPantalla(p); };
    s.alCambiarEstado = [this, id](const EstadoSesionDto& e) {
        Abierta& mia = m_abiertas.at(id);
        const bool entro = e.fase == FaseSesion::Conectada && mia.fase != e.fase;
        mia.fase = e.fase;
        mia.vista->setEstado(e);
        contar();
        if (entro) {
            m_ventana.intentar([&] { m_servidores.marcarConexion(mia.servidor.id, std::time(nullptr)); });
            if (alConectar)
                alConectar();
        }
    };
    s.alPedirHuella = [this](const HuellaDto& h, std::function<void(bool)> responder) {
        m_huellas.comprobar(h, std::move(responder));
    };
    s.alPedirSecreto = [this, id](const std::string& pregunta, std::function<void(std::optional<std::string>)> responder) {
        const ServidorDto& servidor = m_abiertas.at(id).servidor;
        m_ventana.pedirSecreto("Entrar en «" + servidor.nombre() + "»", servidor.direccion() + " · " + pregunta,
                               "Continuar", std::move(responder));
    };
    v.terminal().alEscribir = [&s](const std::string& bytes) { s.escribir(bytes); };
    v.terminal().alTecla = [&s](const TeclaDto& t) { s.tecla(t); };
    v.terminal().alPegar = [&s](const std::string& texto) { s.pegar(texto); };
    v.terminal().alRueda = [&s](int lineas, int columna, int fila) { s.rueda(lineas, columna, fila); };
    v.terminal().alRaton = [&s](int boton, bool pulsado, int columna, int fila) { s.raton(boton, pulsado, columna, fila); };
    v.terminal().alDesplazar = [&s](int lineas) { s.desplazar(lineas); };
    v.terminal().alLeer = [&s](PosicionDto desde, PosicionDto hasta) { return s.leer(desde, hasta); };
    v.terminal().alMedir = [&s](int columnas, int filas) { s.redimensionar(columnas, filas); };
    v.alReconectar = [&s] { s.conectar(); };
    v.alCerrar = [this, id] { luego([this, id] { cerrar(id); }); };
    s.conectar();
}

void SesionesController::cerrar(int id)
{
    const auto it = m_abiertas.find(id);
    if (it == m_abiertas.end())
        return;
    if (it->second.fase == FaseSesion::Conectada && m_ajustes.preferencias().confirmarCierre)
        m_ventana.preguntar("¿Cerrar «" + it->second.servidor.nombre() + "»?",
                            "La sesión sigue conectada; lo que esté en marcha se interrumpirá.", "Cerrar",
                            [this, id] { quitar(id); });
    else
        quitar(id);
}

void SesionesController::cerrarActual()
{
    if (m_ventana.seccion() == "terminales")
        cerrar(m_ventana.terminales().actual());
}

void SesionesController::quitar(int id)
{
    if (!m_abiertas.contains(id))
        return;
    // Antes la vista, que llama a la sesión.
    m_ventana.terminales().quitar(id);
    m_abiertas.erase(id);
    contar();
}

int SesionesController::conectadas() const
{
    return int(std::ranges::count_if(m_abiertas, [](const auto& a) { return a.second.fase == FaseSesion::Conectada; }));
}

void SesionesController::contar() { m_ventana.setSesiones(conectadas()); }

int64_t SesionesController::servidorActual() const
{
    const auto it = m_abiertas.find(m_ventana.terminales().actual());
    return it != m_abiertas.end() && it->second.fase == FaseSesion::Conectada ? it->second.servidor.id : 0;
}

void SesionesController::enviar(const std::string& texto, bool intro)
{
    if (servidorActual() == 0)
        return;
    Sesion& s = *m_abiertas.at(m_ventana.terminales().actual()).sesion;
    s.pegar(texto);
    if (intro)
        s.tecla({Tecla::Intro});
}
