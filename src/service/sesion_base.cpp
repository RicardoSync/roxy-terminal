#include "service/sesion_base.h"

SesionBase::SesionBase()
{
    m_emulador.alEnviar = [this](const std::string& bytes) {
        if (m_encendida)
            enviar(bytes);
    };
}

void SesionBase::escribir(const std::string& bytes)
{
    if (!m_encendida)
        return;
    m_emulador.irAlFinal();
    enviar(bytes);
    avisar();
}

void SesionBase::tecla(const TeclaDto& tecla)
{
    if (!m_encendida)
        return;
    m_emulador.irAlFinal();
    m_emulador.tecla(tecla);
    avisar();
}

void SesionBase::pegar(const std::string& texto)
{
    if (!m_encendida)
        return;
    m_emulador.irAlFinal();
    m_emulador.pegar(texto);
    avisar();
}

void SesionBase::rueda(int lineas, int columna, int fila)
{
    if (!m_encendida)
        return desplazar(lineas);
    m_emulador.rueda(lineas, columna, fila);
    avisar();
}

void SesionBase::raton(int boton, bool pulsado, int columna, int fila)
{
    if (m_encendida)
        m_emulador.raton(boton, pulsado, columna, fila);
}

void SesionBase::desplazar(int lineas)
{
    m_emulador.desplazar(lineas);
    avisar();
}

void SesionBase::redimensionar(int columnas, int filas)
{
    m_emulador.redimensionar(columnas, filas);
    avisar();
}

void SesionBase::estado(FaseSesion fase, const std::string& mensaje)
{
    if (alCambiarEstado)
        alCambiarEstado({fase, mensaje});
}

void SesionBase::avisar()
{
    if (!alCambiarPantalla)
        return;
    PantallaDto p = m_emulador.pantalla();
    p.cursorVisible = p.cursorVisible && m_encendida;
    p.raton = p.raton && m_encendida;
    alCambiarPantalla(p);
}

void SesionBase::reiniciar()
{
    m_emulador.reiniciar();
    m_encendida = true;
}

void SesionBase::apagar()
{
    m_encendida = false;
    avisar();
}
