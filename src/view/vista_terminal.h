#pragma once

#include <functional>
#include <memory>
#include <string>

#include "dto/pantalla.h"
#include "dto/preferencias.h"
#include "dto/tecla.h"
#include "ui/glyph_run.h"
#include "ui/view.h"

// Dibuja una pantalla ya interpretada y convierte el teclado en bytes. No sabe
// nada de SSH ni de secuencias de escape de salida.
class VistaTerminal : public cutefish::ui::View
{
public:
    VistaTerminal();
    void setPantalla(const PantallaDto& pantalla);
    void setPreferencias(const PreferenciasDto& preferencias);
    const PantallaDto& pantalla() const { return m_pantalla; }
    // Lo que se lee, línea por línea y sin los espacios del final.
    std::string texto() const;
    std::string seleccion() const;
    // La elegida; si falta o no es de ancho fijo, la monoespaciada del sistema.
    static std::string fuente(const PreferenciasDto& preferencias);

    std::function<void(const std::string& bytes)> alEscribir;
    std::function<void(const TeclaDto&)> alTecla;
    std::function<void(const std::string& texto)> alPegar;
    std::function<void(int columnas, int filas)> alMedir;
    // Positivo hacia abajo: la rueda sobre una celda, y moverse por el historial.
    std::function<void(int lineas, int columna, int fila)> alRueda;
    std::function<void(int lineas)> alDesplazar;
    // Lo que se pulsa cuando el programa usa el ratón; con Mayús, se selecciona.
    std::function<void(int boton, bool pulsado, int columna, int fila)> alRaton;
    // El texto entre dos sitios, que pueden no estar a la vista.
    std::function<std::string(PosicionDto desde, PosicionDto hasta)> alLeer;
    // Clic derecho, con el puntero en coordenadas de la ventana.
    std::function<void(cutefish::ui::PointF)> alMenu;

    void copiar();
    void pegar();

    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    bool acceptsTextInput() const override { return true; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void focusIn(cutefish::ui::FocusReason) override { requestPaint(); }
    void focusOut() override { requestPaint(); }
    bool keyPress(const cutefish::ui::KeyEvent& event) override;
    void textInput(const cutefish::ui::TextInputEvent& event) override;
    cutefish::ui::TextInputState textInputState() const override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerMove(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;
    bool scroll(const cutefish::ui::ScrollEvent& event) override;

private:
    void medir();
    void mandarRaton(int boton, bool pulsado, cutefish::ui::PointF punto);
    PosicionDto posicionEn(cutefish::ui::PointF punto) const;
    void elegirPalabra(PosicionDto donde);
    void quitarSeleccion();

    PantallaDto m_pantalla;
    PreferenciasDto m_preferencias;
    std::unique_ptr<cutefish::ui::GlyphRenderer> m_normal;
    std::unique_ptr<cutefish::ui::GlyphRenderer> m_negrita;
    double m_escala = 0;
    // En píxeles del dispositivo, enteros, para que las celdas no dejen juntas.
    int m_celdaAncho = 0;
    int m_celdaAlto = 0;
    int m_base = 0;
    int m_columnas = 0;
    int m_filas = 0;
    // Iguales: sin selección.
    PosicionDto m_ancla;
    PosicionDto m_fin;
    int m_boton = 0;    // el que se pulsó dentro del programa
    PosicionDto m_raton; // la última celda que se le dijo
    double m_rueda = 0; // lo que falta para una línea entera
    std::shared_ptr<int> m_viva = std::make_shared<int>(0);
};
