#include "service/emulador.h"

#include <algorithm>
#include <cstdlib>
#include <vterm.h>

#include "util/texto.h"

namespace {

constexpr size_t kMaxHistorial = 10'000;
constexpr uint32_t kMitad = uint32_t(-1); // así marca libvterm la segunda mitad de un ancho

ColorCelda aColor(const VTermState* estado, VTermColor c, bool fondo)
{
    if (fondo ? VTERM_COLOR_IS_DEFAULT_BG(&c) : VTERM_COLOR_IS_DEFAULT_FG(&c))
        return kColorNormal;
    if (VTERM_COLOR_IS_INDEXED(&c) && c.indexed.idx < 16)
        return c.indexed.idx;
    vterm_state_convert_color_to_rgb(estado, &c);
    return kColorRgb | c.rgb.red << 16 | c.rgb.green << 8 | c.rgb.blue;
}

VTermColor deColor(const VTermState* estado, ColorCelda c, bool fondo)
{
    VTermColor texto, atras, r;
    vterm_state_get_default_colors(estado, &texto, &atras);
    if (c == kColorNormal)
        return fondo ? atras : texto;
    if (c & kColorRgb)
        vterm_color_rgb(&r, c >> 16 & 0xFF, c >> 8 & 0xFF, c & 0xFF);
    else
        vterm_color_indexed(&r, uint8_t(c));
    return r;
}

CeldaDto aCelda(const VTermState* estado, const VTermScreenCell& v)
{
    CeldaDto c;
    c.c = v.chars[0] == kMitad ? U'\0' : v.chars[0] == 0 || v.attrs.conceal ? U' ' : char32_t(v.chars[0]);
    c.texto = aColor(estado, v.fg, false);
    c.fondo = aColor(estado, v.bg, true);
    c.negrita = v.attrs.bold;
    c.subrayada = v.attrs.underline != VTERM_UNDERLINE_OFF;
    c.invertida = v.attrs.reverse;
    return c;
}

bool enBlanco(const CeldaDto& c)
{
    return c.c == U' ' && c.fondo == kColorNormal && !c.invertida && !c.subrayada;
}

} // namespace

// libvterm avisa por aquí de lo que cambia.
struct Emulador::Vterm
{
    VTerm* vt;
    VTermScreen* pantalla;
    VTermState* estado;

    explicit Vterm(Emulador& e)
        : vt(vterm_new(e.m_filas, e.m_columnas))
        , pantalla(vterm_obtain_screen(vt))
        , estado(vterm_obtain_state(vt))
    {
        static const VTermScreenCallbacks avisos = {
            .damage = nullptr,
            .moverect = nullptr,
            .movecursor = [](VTermPos p, VTermPos, int, void* u) {
                auto& yo = *static_cast<Emulador*>(u);
                yo.m_cursorX = p.col;
                yo.m_cursorY = p.row;
                return 1;
            },
            .settermprop = [](VTermProp prop, VTermValue* v, void* u) {
                auto& yo = *static_cast<Emulador*>(u);
                if (prop == VTERM_PROP_CURSORVISIBLE)
                    yo.m_cursorVisible = v->boolean;
                else if (prop == VTERM_PROP_ALTSCREEN)
                    yo.m_alterna = v->boolean;
                else if (prop == VTERM_PROP_MOUSE)
                    yo.m_raton = v->number != VTERM_PROP_MOUSE_NONE;
                return 1;
            },
            .bell = nullptr,
            .resize = nullptr,
            .sb_pushline = [](int n, const VTermScreenCell* celdas, void* u) {
                auto& yo = *static_cast<Emulador*>(u);
                Linea l;
                l.reserve(size_t(n));
                for (int i = 0; i < n; ++i)
                    l.push_back(aCelda(yo.m_vt->estado, celdas[i]));
                while (!l.empty() && enBlanco(l.back()))
                    l.pop_back();
                l.shrink_to_fit();
                yo.m_historial.push_back(std::move(l));
                if (yo.m_historial.size() > kMaxHistorial) {
                    yo.m_historial.pop_front();
                    ++yo.m_descartadas;
                }
                // Quien está leyendo más arriba no pierde el sitio.
                if (yo.m_subidas > 0)
                    yo.m_subidas = std::min(yo.m_subidas + 1, int(yo.m_historial.size()));
                return 1;
            },
            .sb_popline = [](int n, VTermScreenCell* celdas, void* u) {
                auto& yo = *static_cast<Emulador*>(u);
                if (yo.m_historial.empty())
                    return 0;
                Linea l = std::move(yo.m_historial.back());
                yo.m_historial.pop_back();
                yo.m_subidas = std::max(0, yo.m_subidas - 1);
                l.resize(size_t(n));
                // Media letra cortada por el borde.
                if (n > 0 && l[0].c == 0)
                    l[0].c = U' ';
                for (int i = 0; i < n; ++i) {
                    const CeldaDto& c = l[size_t(i)];
                    VTermScreenCell v {};
                    v.chars[0] = c.c == 0 ? kMitad : enBlanco(c) ? 0 : uint32_t(c.c);
                    v.width = i + 1 < n && l[size_t(i) + 1].c == 0 ? 2 : 1;
                    v.attrs.bold = c.negrita;
                    v.attrs.underline = c.subrayada ? VTERM_UNDERLINE_SINGLE : VTERM_UNDERLINE_OFF;
                    v.attrs.reverse = c.invertida;
                    v.fg = deColor(yo.m_vt->estado, c.texto, false);
                    v.bg = deColor(yo.m_vt->estado, c.fondo, true);
                    celdas[i] = v;
                }
                return 1;
            },
            .sb_clear = [](void* u) {
                auto& yo = *static_cast<Emulador*>(u);
                yo.m_descartadas += int64_t(yo.m_historial.size());
                yo.m_historial.clear();
                yo.m_subidas = 0;
                return 1;
            },
        };
        vterm_set_utf8(vt, 1);
        vterm_output_set_callback(vt, [](const char* s, size_t n, void* u) {
            auto& yo = *static_cast<Emulador*>(u);
            if (yo.alEnviar)
                yo.alEnviar({s, n});
        }, &e);
        vterm_screen_set_callbacks(pantalla, &avisos, &e);
        vterm_screen_enable_altscreen(pantalla, 1);
        vterm_screen_reset(pantalla, 1);
    }
    ~Vterm() { vterm_free(vt); }
};

Emulador::Emulador() { reiniciar(); }
Emulador::~Emulador() = default;

void Emulador::reiniciar()
{
    m_descartadas += int64_t(m_historial.size()) + m_filas;
    m_historial.clear();
    m_subidas = m_cursorX = m_cursorY = 0;
    m_cursorVisible = true;
    m_alterna = m_raton = false;
    m_vt = std::make_unique<Vterm>(*this);
}

void Emulador::recibir(const std::string& bytes) { vterm_input_write(m_vt->vt, bytes.data(), bytes.size()); }

void Emulador::redimensionar(int columnas, int filas)
{
    columnas = std::clamp(columnas, 2, 1000);
    filas = std::clamp(filas, 1, 1000);
    if (columnas == m_columnas && filas == m_filas)
        return;
    m_columnas = columnas;
    m_filas = filas;
    vterm_set_size(m_vt->vt, filas, columnas);
    vterm_screen_flush_damage(m_vt->pantalla);
    VTermPos p;
    vterm_state_get_cursorpos(m_vt->estado, &p);
    m_cursorX = std::clamp(p.col, 0, columnas - 1);
    m_cursorY = std::clamp(p.row, 0, filas - 1);
}

void Emulador::tecla(const TeclaDto& t)
{
    int mod = (t.mayus ? VTERM_MOD_SHIFT : 0) | (t.alt ? VTERM_MOD_ALT : 0) | (t.ctrl ? VTERM_MOD_CTRL : 0);
    VTermKey k = VTERM_KEY_NONE;
    switch (t.tecla) {
    // Con Ctrl o Mayús, libvterm usaría en estas una forma que casi ningún
    // programa entiende.
    case Tecla::Intro: k = VTERM_KEY_ENTER; mod &= VTERM_MOD_ALT; break;
    case Tecla::Retroceso: k = VTERM_KEY_BACKSPACE; mod &= VTERM_MOD_ALT; break;
    case Tecla::Escape: k = VTERM_KEY_ESCAPE; mod &= VTERM_MOD_ALT; break;
    case Tecla::Tabulador: k = VTERM_KEY_TAB; mod &= VTERM_MOD_SHIFT; break;
    case Tecla::Arriba: k = VTERM_KEY_UP; break;
    case Tecla::Abajo: k = VTERM_KEY_DOWN; break;
    case Tecla::Izquierda: k = VTERM_KEY_LEFT; break;
    case Tecla::Derecha: k = VTERM_KEY_RIGHT; break;
    case Tecla::Insertar: k = VTERM_KEY_INS; break;
    case Tecla::Suprimir: k = VTERM_KEY_DEL; break;
    case Tecla::Inicio: k = VTERM_KEY_HOME; break;
    case Tecla::Fin: k = VTERM_KEY_END; break;
    case Tecla::RePag: k = VTERM_KEY_PAGEUP; break;
    case Tecla::AvPag: k = VTERM_KEY_PAGEDOWN; break;
    case Tecla::Funcion: k = VTermKey(VTERM_KEY_FUNCTION(t.numero)); break;
    }
    vterm_keyboard_key(m_vt->vt, k, VTermModifier(mod));
}

void Emulador::pegar(const std::string& texto)
{
    std::string limpio;
    for (size_t i = 0; i < texto.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(texto[i]);
        // Como al teclear: cada salto de línea es un Intro.
        if (c == '\n' && (i == 0 || texto[i - 1] != '\r'))
            limpio += '\r';
        // Los demás controles fuera: un ESC podría acabar el pegado antes de
        // tiempo y colar órdenes.
        else if (c == '\t' || c == '\r' || (c >= ' ' && c != 0x7F))
            limpio += char(c);
    }
    if (limpio.empty() || !alEnviar)
        return;
    vterm_keyboard_start_paste(m_vt->vt);
    alEnviar(limpio);
    vterm_keyboard_end_paste(m_vt->vt);
}

void Emulador::raton(int boton, bool pulsado, int columna, int fila)
{
    // libvterm solo manda lo que el programa pidió.
    vterm_mouse_move(m_vt->vt, std::clamp(fila, 0, m_filas - 1), std::clamp(columna, 0, m_columnas - 1), VTERM_MOD_NONE);
    if (boton != 0)
        vterm_mouse_button(m_vt->vt, boton, pulsado, VTERM_MOD_NONE);
}

void Emulador::rueda(int lineas, int columna, int fila)
{
    if (m_raton) {
        vterm_mouse_move(m_vt->vt, std::clamp(fila, 0, m_filas - 1), std::clamp(columna, 0, m_columnas - 1),
                         VTERM_MOD_NONE);
        for (int i = 0; i < std::abs(lineas); ++i)
            vterm_mouse_button(m_vt->vt, lineas < 0 ? 4 : 5, true, VTERM_MOD_NONE);
    } else if (m_alterna) {
        for (int i = 0; i < std::abs(lineas); ++i)
            tecla({lineas < 0 ? Tecla::Arriba : Tecla::Abajo});
    } else {
        desplazar(lineas);
    }
}

void Emulador::desplazar(int lineas)
{
    m_subidas = int(std::clamp<int64_t>(int64_t(m_subidas) - lineas, 0, int64_t(m_historial.size())));
}

Emulador::Linea Emulador::linea(int64_t absoluta) const
{
    const int64_t i = absoluta - m_descartadas;
    const int64_t n = int64_t(m_historial.size());
    Linea l;
    if (i < 0 || i >= n + m_filas)
        return l;
    if (i < n) {
        l = m_historial[size_t(i)];
    } else {
        l.reserve(size_t(m_columnas));
        for (int x = 0; x < m_columnas; ++x) {
            VTermScreenCell v;
            vterm_screen_get_cell(m_vt->pantalla, {int(i - n), x}, &v);
            l.push_back(aCelda(m_vt->estado, v));
        }
    }
    l.resize(size_t(m_columnas));
    return l;
}

PantallaDto Emulador::pantalla() const
{
    PantallaDto p;
    p.columnas = m_columnas;
    p.filas = m_filas;
    p.historial = int(m_historial.size());
    p.subidas = m_subidas;
    p.primera = m_descartadas + p.historial - m_subidas;
    p.celdas.clear();
    p.celdas.reserve(size_t(m_columnas) * m_filas);
    for (int y = 0; y < m_filas; ++y) {
        const Linea l = linea(p.primera + y);
        p.celdas.insert(p.celdas.end(), l.begin(), l.end());
    }
    p.raton = m_raton;
    p.cursorX = std::min(m_cursorX, m_columnas - 1);
    p.cursorY = m_cursorY + m_subidas;
    p.cursorVisible = m_cursorVisible && p.cursorY < m_filas;
    return p;
}

std::string Emulador::leer(PosicionDto desde, PosicionDto hasta) const
{
    std::string todo;
    desde.linea = std::max(desde.linea, m_descartadas);
    hasta.linea = std::min(hasta.linea, m_descartadas + int64_t(m_historial.size()) + m_filas - 1);
    for (int64_t y = desde.linea; y <= hasta.linea; ++y) {
        const Linea l = linea(y);
        const int a = y == desde.linea ? desde.columna : 0;
        const int b = y == hasta.linea ? std::min(hasta.columna, m_columnas) : m_columnas;
        std::string s;
        for (int x = a; x < b; ++x) {
            if (l[size_t(x)].c != 0)
                s += texto::aUtf8(l[size_t(x)].c);
        }
        // Una línea llena hasta el borde sigue en la de abajo: es la misma.
        const bool sigue = b == m_columnas && !enBlanco(l.back());
        if (!sigue)
            s.erase(s.find_last_not_of(' ') + 1);
        todo += s;
        if (y < hasta.linea && !sigue)
            todo += '\n';
    }
    return todo;
}
