#include "view/componentes.h"

#include "version.h"

#include <algorithm>

#include "ui/scroll_view.h"

using namespace cutefish;
using ui::ColorId;

namespace componentes {

ui::LayoutHints ancho()
{
    ui::LayoutHints h;
    h.fillWidth = true;
    return h;
}

ui::LayoutHints todo()
{
    ui::LayoutHints h = ancho();
    h.fillHeight = true;
    return h;
}

ui::LayoutHints anchoFijo(double ancho)
{
    ui::LayoutHints h;
    h.preferredWidth = ancho;
    return h;
}

ui::Label* rotulo(ui::View* padre, const std::string& contenido, int peso, ColorId color)
{
    auto* l = padre->addChild<ui::Label>(contenido);
    l->setWeight(peso);
    l->setColor(color);
    l->setLayoutHints(ancho());
    return l;
}

void vaciar(ui::View* padre)
{
    while (!padre->children().empty())
        padre->takeChild(padre->children().back().get());
}

ui::Column* desplazable(ui::View* padre)
{
    auto* vista = padre->addChild<ui::ScrollView>();
    vista->setLayoutHints(todo());
    auto* columna = vista->setContent<ui::Column>();
    columna->setMargins({20, 4, 20, 24});
    columna->setSpacing(10);
    return columna;
}

ui::Row* cabecera(ui::View* padre, const std::string& titulo)
{
    auto* fila = padre->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setMargins({20, 6, 20, 12});
    fila->setSpacing(8);
    rotulo(fila, titulo, 700)->setFontSize(20);
    return fila;
}

ui::TextField* campo(ui::View* padre, const std::string& titulo, const std::string& nombre, const std::string& ejemplo)
{
    auto* c = padre->addChild<ui::Column>();
    c->setLayoutHints(ancho());
    c->setSpacing(4);
    rotulo(c, titulo, 500, ColorId::DisabledText)->setFontSize(11);
    auto* f = c->addChild<ui::TextField>();
    f->setName(nombre);
    f->setPlaceholder(ejemplo);
    f->setLayoutHints(ancho());
    return f;
}

ui::Label* rotuloError(ui::View* padre)
{
    auto* l = rotulo(padre, {}, 500);
    l->setName("error");
    l->setColor(ui::accent::red);
    l->setWrap(true);
    l->setVisible(false);
    return l;
}

void ponerError(ui::Label* l, const std::string& error)
{
    l->setText(error);
    l->setVisible(!error.empty());
}

Pie pie(ui::View* padre, const std::string& aceptar)
{
    auto* fila = padre->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setSpacing(10);
    Pie p {fila->addChild<ui::DialogButton>("Cancelar"), fila->addChild<ui::DialogButton>(aceptar, true)};
    p.cancelar->setLayoutHints(ancho());
    p.cancelar->setName("cancelar");
    p.aceptar->setLayoutHints(ancho());
    p.aceptar->setName("aceptar");
    return p;
}

Tarjeta::Tarjeta()
{
    setLayoutHints(ancho());
    setMargins({12, 10, 12, 10});
    setSpacing(12);
}

void Tarjeta::paint(ui::Painter& painter)
{
    const ui::Theme& tema = ui::Theme::current();
    painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.secondBackground, ui::themeCorners());
    if (m_encima && alPulsar)
        painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.text.withAlpha(0.05), ui::themeCorners());
}

void Tarjeta::pointerEnter()
{
    m_encima = true;
    requestPaint();
}

void Tarjeta::pointerLeave()
{
    m_encima = false;
    requestPaint();
}

void Tarjeta::pointerPress(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Right && alMenu)
        alMenu(mapToWindow(event.position));
}

void Tarjeta::pointerRelease(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Left && localRect().contains(event.position) && alPulsar)
        alPulsar();
}

Insignia::Insignia(const std::string& glifo, ui::Color color, double lado)
    : m_icono(addChild<ui::Icon>(glifo, lado * 0.56))
    , m_color(color)
    , m_lado(lado)
{
    m_icono->setColor(ui::Color::rgb(0xFFFFFF));
}

void Insignia::layout()
{
    const double lado = m_lado * 0.56;
    const ui::RectF r = localRect();
    m_icono->setGeometry({(r.width - lado) / 2, (r.height - lado) / 2, lado, lado});
}

void Insignia::paint(ui::Painter& painter)
{
    painter.fillRoundedRect(localRect(), m_lado * 0.27, m_color, ui::themeCorners());
}

void hueco(ui::View* padre, double alto)
{
    ui::LayoutHints h;
    h.preferredHeight = alto;
    padre->addChild<ui::View>()->setLayoutHints(h);
}

ui::ImageView* logotipo(ui::View* padre, double lado)
{
    auto* v = padre->addChild<ui::ImageView>(version::logotipo());
    ui::LayoutHints h;
    h.preferredWidth = h.preferredHeight = lado;
    h.alignment = ui::Alignment::Center;
    v->setLayoutHints(h);
    v->setName("logotipo");
    return v;
}

BotonIcono::BotonIcono(const std::string& glifo, const std::string& ayuda, double lado)
    : m_icono(addChild<ui::Icon>(glifo, 16))
    , m_lado(lado)
{
    setToolTip(ayuda);
}

void BotonIcono::layout()
{
    const ui::RectF r = localRect();
    m_icono->setGeometry({(r.width - 16) / 2, (r.height - 16) / 2, 16, 16});
}

void BotonIcono::paint(ui::Painter& painter)
{
    const ui::Theme& tema = ui::Theme::current();
    if (m_marcado)
        painter.fillRoundedRect(localRect(), tema.smallRadius, tema.highlight.withAlpha(0.22), ui::themeCorners());
    if (m_encima && isEnabled())
        painter.fillRoundedRect(localRect(), tema.smallRadius, tema.text.withAlpha(0.09), ui::themeCorners());
}

void BotonIcono::setMarcado(bool marcado)
{
    m_marcado = marcado;
    requestPaint();
}

void BotonIcono::enabledChanged() { m_icono->setOpacity(isEnabled() ? 1 : 0.35); }

void BotonIcono::pointerEnter()
{
    m_encima = true;
    requestPaint();
}

void BotonIcono::pointerLeave()
{
    m_encima = false;
    requestPaint();
}

void BotonIcono::pointerRelease(const ui::PointerEvent& event)
{
    if (event.button == ui::MouseButton::Left && isEnabled() && localRect().contains(event.position) && alPulsar)
        alPulsar();
}

Rejilla::Rejilla(double anchoMinimo, double alto, double espacio)
    : m_ancho(anchoMinimo)
    , m_alto(alto)
    , m_espacio(espacio)
{
    setLayoutHints(ancho());
}

int Rejilla::columnas(double ancho) const { return std::max(1, int((ancho + m_espacio) / (m_ancho + m_espacio))); }

double Rejilla::heightForWidth(double ancho) const
{
    const int n = int(children().size());
    const int c = columnas(ancho);
    const int filas = (n + c - 1) / c;
    return filas == 0 ? 0 : filas * m_alto + (filas - 1) * m_espacio;
}

void Rejilla::layout()
{
    const double total = localRect().width;
    const int c = columnas(total);
    const double w = (total - (c - 1) * m_espacio) / c;
    int i = 0;
    for (const auto& hijo : children()) {
        hijo->setGeometry({(i % c) * (w + m_espacio), (i / c) * (m_alto + m_espacio), w, m_alto});
        ++i;
    }
}

Vacio::Vacio(const std::string& glifo, const std::string& titulo, const std::string& texto, const std::string& boton)
{
    setLayoutHints(todo());
    setMargins({24, 24, 24, 24});
    setSpacing(8);
    ui::LayoutHints centro;
    centro.alignment = ui::Alignment::Center;
    addStretch();
    auto* icono = addChild<ui::Icon>(glifo, 44);
    icono->setColor(ColorId::DisabledText);
    icono->setLayoutHints(centro);
    m_titulo = rotulo(this, titulo, 600);
    m_titulo->setFontSize(16);
    m_titulo->setTextAlignment(ui::Label::TextAlignment::Center);
    m_texto = rotulo(this, texto, 400, ColorId::DisabledText);
    m_texto->setTextAlignment(ui::Label::TextAlignment::Center);
    m_texto->setWrap(true);
    if (!boton.empty()) {
        auto* b = addChild<ui::DialogButton>(boton, true);
        b->setName("vacio:boton");
        centro.preferredWidth = 180;
        b->setLayoutHints(centro);
        b->onClicked = [this] {
            if (alPulsar)
                alPulsar();
        };
    }
    addStretch();
}

void Vacio::setTextos(const std::string& titulo, const std::string& texto)
{
    m_titulo->setText(titulo);
    m_texto->setText(texto);
}

} // namespace componentes
