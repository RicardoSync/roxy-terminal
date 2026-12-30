#include "view/vista_terminal.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "ui/clipboard.h"
#include "ui/keys.h"
#include "ui/painter.h"
#include "ui/theme.h"
#include "ui/window.h"
#include "util/texto.h"
#include "view/esquemas.h"

using namespace cutefish;

namespace {

constexpr double kMargen = 10;

ui::Color color(ColorCelda c, const Esquema& e, ui::Color normal)
{
    if (c >= 0 && c < 16)
        return ui::Color::rgb(e.paleta[size_t(c)]);
    return c & kColorRgb && c > 0 ? ui::Color::rgb(uint32_t(c) & 0xFFFFFF) : normal;
}

} // namespace

VistaTerminal::VistaTerminal()
{
    m_pantalla.cursorVisible = false; // hasta que llegue una de verdad
    setCursorShape(ui::CursorShape::Text);
    setClipsChildren(true);
}

void VistaTerminal::setPantalla(const PantallaDto& pantalla)
{
    if (pantalla.columnas != m_pantalla.columnas || pantalla.filas != m_pantalla.filas)
        m_ancla = m_fin = {};
    m_pantalla = pantalla;
    requestPaint();
    updateTextInput();
}

void VistaTerminal::setPreferencias(const PreferenciasDto& preferencias)
{
    m_preferencias = preferencias;
    m_escala = 0;
    medir();
    requestPaint();
}

std::string VistaTerminal::fuente(const PreferenciasDto& preferencias)
{
    for (const std::string& f : {preferencias.fuente, ui::Theme::current().fixedFontFamily, std::string("monospace")}) {
        if (!f.empty() && ui::FontMetrics({f, 10}).fixedPitch())
            return f;
    }
    for (const ui::FontFamily& f : ui::fontFamilies()) {
        if (f.fixedPitch)
            return f.name;
    }
    return "monospace";
}

void VistaTerminal::medir()
{
    const ui::RectF r = localRect();
    if (!window() || r.width <= 0 || r.height <= 0)
        return;
    const double escala = window()->scale();
    if (escala != m_escala) {
        m_escala = escala;
        ui::FontSpec fuente {VistaTerminal::fuente(m_preferencias), m_preferencias.tamanoFuente};
        const ui::FontMetrics medidas(fuente, escala);
        m_celdaAncho = std::max(1, int(std::lround(medidas.horizontalAdvanceF("M") * escala)));
        m_celdaAlto = std::max(1, int(std::ceil(medidas.lineSpacingF() * escala)));
        m_base = int(std::lround(medidas.ascentF() * escala));
        m_normal = std::make_unique<ui::GlyphRenderer>(fuente, escala);
        fuente.bold = true;
        m_negrita = std::make_unique<ui::GlyphRenderer>(fuente, escala);
    }
    const int columnas = std::max(2, int((r.width - 2 * kMargen) * escala) / m_celdaAncho);
    const int filas = std::max(1, int((r.height - 2 * kMargen) * escala) / m_celdaAlto);
    if (columnas == m_columnas && filas == m_filas)
        return;
    m_columnas = columnas;
    m_filas = filas;
    if (alMedir)
        alMedir(columnas, filas);
}

void VistaTerminal::layout() { medir(); }

void VistaTerminal::paint(ui::Painter& painter)
{
    const auto& todos = esquemas();
    const Esquema& e = todos[size_t(std::clamp(m_preferencias.esquema, 0, int(todos.size()) - 1))];
    painter.fillRect(localRect(), e.fondo);
    // La ventana pudo cambiar a una pantalla con otra escala.
    if (!window() || m_escala != window()->scale())
        medir();
    if (!m_normal)
        return;

    painter.save();
    const double margen = std::round(kMargen * m_escala) / m_escala;
    painter.translate({margen, margen});
    const PosicionDto desde = std::min(m_ancla, m_fin);
    const PosicionDto hasta = std::max(m_ancla, m_fin);
    const bool foco = hasFocus();
    struct Trozo
    {
        ui::Color color;
        bool negrita;
        std::vector<ui::GlyphCluster> letras;
    };
    for (int y = 0; y < m_pantalla.filas; ++y) {
        std::vector<Trozo> trozos;
        for (int x = 0; x < m_pantalla.columnas; ++x) {
            const CeldaDto& c = m_pantalla.en(x, y);
            ui::Color texto = color(c.texto, e, e.texto);
            ui::Color fondo = color(c.fondo, e, e.fondo);
            if (c.invertida)
                std::swap(texto, fondo);
            const PosicionDto aqui {m_pantalla.primera + y, x};
            const ui::Rect celda {x * m_celdaAncho, y * m_celdaAlto, m_celdaAncho, m_celdaAlto};
            if (fondo != e.fondo)
                ui::fillDeviceRect(painter, celda, fondo);
            if (aqui >= desde && aqui < hasta)
                ui::fillDeviceRect(painter, celda, ui::Theme::current().highlight.withAlpha(0.4));
            if (m_pantalla.cursorVisible && x == m_pantalla.cursorX && y == m_pantalla.cursorY) {
                if (foco) {
                    ui::fillDeviceRect(painter, celda, e.cursor);
                    texto = e.fondo;
                } else {
                    // Sin el foco, solo el contorno.
                    const int g = std::max(1, int(m_escala));
                    ui::fillDeviceRect(painter, {celda.x, celda.y, celda.width, g}, e.cursor);
                    ui::fillDeviceRect(painter, {celda.x, celda.y + celda.height - g, celda.width, g}, e.cursor);
                    ui::fillDeviceRect(painter, {celda.x, celda.y, g, celda.height}, e.cursor);
                    ui::fillDeviceRect(painter, {celda.x + celda.width - g, celda.y, g, celda.height}, e.cursor);
                }
            }
            if (c.subrayada) {
                const int g = std::max(1, m_celdaAlto / 16);
                ui::fillDeviceRect(painter, {celda.x, celda.y + std::min(m_base + g, m_celdaAlto - g), celda.width, g}, texto);
            }
            if (c.c == U' ' || c.c == 0)
                continue;
            if (trozos.empty() || trozos.back().color != texto || trozos.back().negrita != c.negrita)
                trozos.push_back({texto, c.negrita, {}});
            trozos.back().letras.push_back({std::u32string_view(&c.c, 1), double(x * m_celdaAncho)});
        }
        for (const Trozo& t : trozos)
            (t.negrita ? m_negrita : m_normal)->draw(painter, t.color, y * m_celdaAlto + m_base, t.letras);
    }
    painter.restore();
    // Dónde se está del historial, solo si no es el final.
    if (m_pantalla.subidas > 0) {
        const ui::RectF r = localRect();
        const double total = m_pantalla.historial + m_pantalla.filas;
        const double alto = std::max(24.0, r.height * m_pantalla.filas / total);
        const double y = (r.height - alto) * (m_pantalla.historial - m_pantalla.subidas) / m_pantalla.historial;
        painter.fillRoundedRect({r.right() - 7, y, 4, alto}, 2, e.texto.withAlpha(0.45));
    }
}

bool VistaTerminal::keyPress(const ui::KeyEvent& event)
{
    namespace key = ui::key;
    const bool ctrl = event.modifiers & ui::ControlModifier;
    const bool mayus = event.modifiers & ui::ShiftModifier;
    // Super es de los atajos del escritorio y de la aplicación.
    if (event.modifiers & ui::SuperModifier)
        return false;
    if (ctrl && mayus) {
        if (event.key == key::letter('C') || event.key == 'C') {
            copiar();
            return true;
        }
        if (event.key == key::letter('V') || event.key == 'V') {
            pegar();
            return true;
        }
        return false;
    }
    if (mayus && alDesplazar) {
        const int pagina = std::max(1, m_pantalla.filas - 1);
        int lineas = 0;
        switch (event.key) {
        case key::PageUp: lineas = -pagina; break;
        case key::PageDown: lineas = pagina; break;
        case key::Home: lineas = -m_pantalla.historial; break;
        case key::End: lineas = m_pantalla.historial; break;
        }
        if (lineas != 0) {
            alDesplazar(lineas);
            return true;
        }
    }

    TeclaDto t {.mayus = mayus, .alt = bool(event.modifiers & ui::AltModifier), .ctrl = ctrl};
    bool especial = true;
    // Las del teclado numérico sin Bloq Num van de 0xff95 a 0xff9f.
    switch (event.key) {
    case key::Return:
    case key::KeypadEnter: t.tecla = Tecla::Intro; break;
    case key::BackSpace: t.tecla = Tecla::Retroceso; break;
    case key::Tab: t.tecla = Tecla::Tabulador; break;
    case key::Escape: t.tecla = Tecla::Escape; break;
    case 0xff97:
    case key::Up: t.tecla = Tecla::Arriba; break;
    case 0xff99:
    case key::Down: t.tecla = Tecla::Abajo; break;
    case 0xff98:
    case key::Right: t.tecla = Tecla::Derecha; break;
    case 0xff96:
    case key::Left: t.tecla = Tecla::Izquierda; break;
    case 0xff95:
    case key::Home: t.tecla = Tecla::Inicio; break;
    case 0xff9c:
    case key::End: t.tecla = Tecla::Fin; break;
    case 0xff9e:
    case key::Insert: t.tecla = Tecla::Insertar; break;
    case 0xff9f:
    case key::Delete: t.tecla = Tecla::Suprimir; break;
    case 0xff9a:
    case key::PageUp: t.tecla = Tecla::RePag; break;
    case 0xff9b:
    case key::PageDown: t.tecla = Tecla::AvPag; break;
    default:
        if (event.key >= key::F1 && event.key < key::F1 + 12) {
            t.tecla = Tecla::Funcion;
            t.numero = int(event.key - key::F1) + 1;
        } else {
            especial = false;
        }
    }
    if (especial) {
        quitarSeleccion();
        if (alTecla)
            alTecla(t);
        return true;
    }

    std::string bytes = event.text;
    if (ctrl) {
        const uint32_t k = event.key >= 'A' && event.key <= 'Z' ? event.key + 32 : event.key;
        if ((k >= 'a' && k <= 'z') || (k >= '[' && k <= '_'))
            bytes = char(k & 0x1F);
        else if (k == ' ' || k == '@')
            bytes = std::string(1, '\0');
        else if (k == '/')
            bytes = "\x1f";
    }
    if (bytes.empty())
        return false;
    if (t.alt)
        bytes.insert(0, "\033");
    quitarSeleccion();
    if (alEscribir)
        alEscribir(bytes);
    return true;
}

void VistaTerminal::textInput(const ui::TextInputEvent& event)
{
    if (!event.commit.empty() && alEscribir)
        alEscribir(event.commit);
}

ui::TextInputState VistaTerminal::textInputState() const
{
    ui::TextInputState s;
    const double e = m_escala > 0 ? m_escala : 1;
    s.cursorRectangle = {kMargen + m_pantalla.cursorX * m_celdaAncho / e, kMargen + m_pantalla.cursorY * m_celdaAlto / e,
                         m_celdaAncho / e, m_celdaAlto / e};
    // Aquí se escriben contraseñas: que el método de entrada no aprenda nada.
    s.hints = ui::SensitiveDataHint;
    return s;
}

PosicionDto VistaTerminal::posicionEn(ui::PointF p) const
{
    if (m_celdaAncho == 0)
        return {};
    const int x = std::clamp(int(std::lround((p.x - kMargen) * m_escala / m_celdaAncho)), 0, m_pantalla.columnas);
    const int y = std::clamp(int(std::floor((p.y - kMargen) * m_escala / m_celdaAlto)), 0, m_pantalla.filas - 1);
    return {m_pantalla.primera + y, x};
}

void VistaTerminal::quitarSeleccion()
{
    m_ancla = m_fin = {};
    requestPaint();
}

void VistaTerminal::elegirPalabra(PosicionDto donde)
{
    const int y = int(donde.linea - m_pantalla.primera);
    // Con lo que suelen llevar rutas y direcciones.
    const auto dentro = [&](int x) {
        const char32_t c = m_pantalla.en(x, y).c;
        return c == 0 || c > 0x7F || (c >= U'0' && c <= U'9') || (c >= U'a' && c <= U'z') || (c >= U'A' && c <= U'Z')
            || std::u32string_view(U"_-./~:@%+=?&#").find(c) != std::u32string_view::npos;
    };
    int a = std::min(donde.columna, m_pantalla.columnas - 1);
    if (!dentro(a) && a > 0)
        --a; // la posición se redondea al borde más cercano
    if (!dentro(a))
        return;
    int b = a + 1;
    while (a > 0 && dentro(a - 1))
        --a;
    while (b < m_pantalla.columnas && dentro(b))
        ++b;
    m_ancla = {donde.linea, a};
    m_fin = {donde.linea, b};
}

void VistaTerminal::pointerPress(const ui::PointerEvent& event)
{
    setFocus(ui::FocusReason::Mouse);
    m_boton = 0;
    if (m_pantalla.raton && m_pantalla.subidas == 0 && alRaton && !(event.modifiers & ui::ShiftModifier)) {
        m_boton = event.button == ui::MouseButton::Left ? 1 : event.button == ui::MouseButton::Middle ? 2
                : event.button == ui::MouseButton::Right ? 3 : 0;
        if (m_boton != 0) {
            quitarSeleccion();
            mandarRaton(m_boton, true, event.position);
            return;
        }
    }
    if (event.button == ui::MouseButton::Left) {
        const PosicionDto p = posicionEn(event.position);
        m_ancla = m_fin = p;
        if (event.clickCount == 2) {
            elegirPalabra(p);
        } else if (event.clickCount == 3) {
            m_ancla.columna = 0;
            m_fin.columna = m_pantalla.columnas;
        }
        requestPaint();
    } else if (event.button == ui::MouseButton::Right && alMenu) {
        alMenu(mapToWindow(event.position));
    }
}

void VistaTerminal::mandarRaton(int boton, bool pulsado, ui::PointF punto)
{
    if (m_celdaAncho == 0)
        return;
    // La celda de debajo, no el borde más cercano como al seleccionar.
    const PosicionDto p {posicionEn(punto).linea - m_pantalla.primera,
                         std::clamp(int((punto.x - kMargen) * m_escala / m_celdaAncho), 0, m_pantalla.columnas - 1)};
    if (boton == 0 && p == m_raton)
        return;
    m_raton = p;
    alRaton(boton, pulsado, p.columna, int(p.linea));
}

void VistaTerminal::pointerRelease(const ui::PointerEvent& event)
{
    if (const int boton = std::exchange(m_boton, 0); boton != 0 && alRaton)
        mandarRaton(boton, false, event.position);
}

void VistaTerminal::pointerMove(const ui::PointerEvent& event)
{
    if (m_boton != 0) {
        mandarRaton(0, false, event.position);
        return;
    }
    if (event.button != ui::MouseButton::Left || event.clickCount > 1)
        return;
    // Al salirse por arriba o por abajo, sigue por el historial.
    if (alDesplazar && event.position.y < 0)
        alDesplazar(-1);
    else if (alDesplazar && event.position.y > localRect().height)
        alDesplazar(1);
    m_fin = posicionEn(event.position);
    requestPaint();
}

bool VistaTerminal::scroll(const ui::ScrollEvent& event)
{
    if (!alRueda || m_celdaAlto == 0)
        return false;
    const double alto = m_celdaAlto / m_escala;
    m_rueda += event.value120Y != 0 ? event.value120Y / 40.0 : event.deltaY / alto;
    const int lineas = int(m_rueda);
    m_rueda = event.stop ? 0 : m_rueda - lineas;
    if (lineas != 0)
        alRueda(lineas, m_pantalla.columnas / 2, m_pantalla.filas / 2);
    return true;
}

std::string VistaTerminal::texto() const
{
    std::string todo;
    for (int y = 0; y < m_pantalla.filas; ++y) {
        std::string linea;
        for (int x = 0; x < m_pantalla.columnas; ++x) {
            if (m_pantalla.en(x, y).c != 0)
                linea += ::texto::aUtf8(m_pantalla.en(x, y).c);
        }
        linea.erase(linea.find_last_not_of(' ') + 1);
        todo += (y ? "\n" : "") + linea;
    }
    return todo;
}

std::string VistaTerminal::seleccion() const
{
    return m_ancla == m_fin || !alLeer ? std::string() : alLeer(std::min(m_ancla, m_fin), std::max(m_ancla, m_fin));
}

void VistaTerminal::copiar()
{
    if (const std::string s = seleccion(); !s.empty())
        ui::Clipboard::setText(s);
}

void VistaTerminal::pegar()
{
    ui::Clipboard::requestText([this, viva = std::weak_ptr<int>(m_viva)](std::string s) {
        if (!viva.expired() && alPegar)
            alPegar(s);
    });
}
