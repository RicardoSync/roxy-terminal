#pragma once

#include <functional>
#include <string>

#include "ui/button.h"
#include "ui/color_id.h"
#include "ui/dialog_window.h"
#include "ui/event.h"
#include "ui/icon.h"
#include "ui/image_view.h"
#include "ui/label.h"
#include "ui/layout.h"
#include "ui/painter.h"
#include "ui/text_field.h"
#include "ui/theme.h"

// Piezas que comparten las páginas.
namespace componentes {

cutefish::ui::LayoutHints ancho();
cutefish::ui::LayoutHints todo();
cutefish::ui::LayoutHints anchoFijo(double ancho);
cutefish::ui::Label* rotulo(cutefish::ui::View* padre, const std::string& contenido, int peso = 400,
                           cutefish::ui::ColorId color = cutefish::ui::ColorId::Text);
void vaciar(cutefish::ui::View* padre);
// Columna con desplazamiento que llena la página.
cutefish::ui::Column* desplazable(cutefish::ui::View* padre);
// Título de página, con sitio a la derecha para sus botones.
cutefish::ui::Row* cabecera(cutefish::ui::View* padre, const std::string& titulo);
// Un campo de formulario con su nombre encima.
cutefish::ui::TextField* campo(cutefish::ui::View* padre, const std::string& titulo, const std::string& nombre,
                               const std::string& ejemplo = {});
// Texto rojo para los errores de un formulario; oculto hasta ponerError().
cutefish::ui::Label* rotuloError(cutefish::ui::View* padre);
void ponerError(cutefish::ui::Label* rotulo, const std::string& error);
// Cancelar y aceptar, al pie de un diálogo.
struct Pie
{
    cutefish::ui::DialogButton* cancelar;
    cutefish::ui::DialogButton* aceptar;
};
Pie pie(cutefish::ui::View* padre, const std::string& aceptar);

// Fila con fondo de tarjeta que se puede pulsar.
class Tarjeta : public cutefish::ui::Row
{
public:
    Tarjeta();
    std::function<void()> alPulsar;
    // Clic derecho, con el puntero en coordenadas de la ventana.
    std::function<void(cutefish::ui::PointF)> alMenu;
    bool acceptsPointer() const override { return alPulsar || alMenu; }

protected:
    void paint(cutefish::ui::Painter& painter) override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerPress(const cutefish::ui::PointerEvent& event) override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    bool m_encima = false;
};

// Icono blanco sobre un cuadrado redondeado de color.
class Insignia : public cutefish::ui::View
{
public:
    Insignia(const std::string& glifo, cutefish::ui::Color color, double lado);
    cutefish::ui::SizeF sizeHint() const override { return {m_lado, m_lado}; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;

private:
    cutefish::ui::Icon* m_icono;
    cutefish::ui::Color m_color;
    double m_lado;
};

void hueco(cutefish::ui::View* padre, double alto);

// El logotipo de la aplicación.
cutefish::ui::ImageView* logotipo(cutefish::ui::View* padre, double lado);

// Un icono que se pulsa, con su ayuda al pasar por encima.
class BotonIcono : public cutefish::ui::View
{
public:
    BotonIcono(const std::string& glifo, const std::string& ayuda, double lado = 28);
    std::function<void()> alPulsar;
    // Encendido, para los que activan algo.
    void setMarcado(bool marcado);
    cutefish::ui::SizeF sizeHint() const override { return {m_lado, m_lado}; }
    bool acceptsPointer() const override { return true; }

protected:
    void layout() override;
    void paint(cutefish::ui::Painter& painter) override;
    void enabledChanged() override;
    void pointerEnter() override;
    void pointerLeave() override;
    void pointerRelease(const cutefish::ui::PointerEvent& event) override;

private:
    cutefish::ui::Icon* m_icono;
    double m_lado;
    bool m_encima = false;
    bool m_marcado = false;
};

// Celdas del mismo tamaño, tantas por fila como quepan.
class Rejilla : public cutefish::ui::View
{
public:
    Rejilla(double anchoMinimo, double alto, double espacio);
    cutefish::ui::SizeF sizeHint() const override { return {m_ancho, heightForWidth(m_ancho)}; }
    double heightForWidth(double ancho) const override;

protected:
    void layout() override;

private:
    int columnas(double ancho) const;
    double m_ancho;
    double m_alto;
    double m_espacio;
};

// Lo que se ve cuando no hay nada: icono, título, explicación y un botón opcional.
class Vacio : public cutefish::ui::Column
{
public:
    Vacio(const std::string& glifo, const std::string& titulo, const std::string& texto,
          const std::string& boton = {});
    void setTextos(const std::string& titulo, const std::string& texto);
    std::function<void()> alPulsar;

private:
    cutefish::ui::Label* m_titulo;
    cutefish::ui::Label* m_texto;
};

} // namespace componentes
