#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "dto/pantalla.h"
#include "dto/tecla.h"

// Una terminal xterm-256color con historial, sobre libvterm. No sabe de dónde
// vienen los bytes. Todo en el hilo de la interfaz.
class Emulador
{
public:
    Emulador();
    ~Emulador();
    Emulador(const Emulador&) = delete;
    Emulador& operator=(const Emulador&) = delete;

    // Vacía y con todos los modos como al principio.
    void reiniciar();
    void recibir(const std::string& bytes);
    void redimensionar(int columnas, int filas);
    void tecla(const TeclaDto& tecla);
    void pegar(const std::string& texto);
    void rueda(int lineas, int columna, int fila);
    void raton(int boton, bool pulsado, int columna, int fila);
    void desplazar(int lineas);
    void irAlFinal() { m_subidas = 0; }

    PantallaDto pantalla() const;
    std::string leer(PosicionDto desde, PosicionDto hasta) const;
    int columnas() const { return m_columnas; }
    int filas() const { return m_filas; }

    // Lo que hay que mandar al servidor: teclas y respuestas de la terminal.
    std::function<void(const std::string& bytes)> alEnviar;

private:
    struct Vterm;
    using Linea = std::vector<CeldaDto>;
    Linea linea(int64_t absoluta) const;

    std::unique_ptr<Vterm> m_vt;
    std::deque<Linea> m_historial;
    int64_t m_descartadas = 0; // líneas que ya no caben en el historial
    int m_columnas = 80;
    int m_filas = 24;
    int m_subidas = 0;
    int m_cursorX = 0;
    int m_cursorY = 0;
    bool m_cursorVisible = true;
    bool m_alterna = false; // pantalla completa: vi, less, htop…
    bool m_raton = false;   // el programa quiere el ratón
};
