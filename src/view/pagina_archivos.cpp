#include "view/pagina_archivos.h"

#include <algorithm>
#include <cmath>

#include "base/collator.h"
#include "base/url.h"
#include "ui/drag.h"
#include "ui/keys.h"
#include "ui/progress_bar.h"
#include "ui/scroll_view.h"
#include "ui/window.h"
#include "util/texto.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {
constexpr const char* kMime = "application/x-roxy-archivos";
constexpr const char* kLista = "text/uri-list";
constexpr uint32_t kF2 = ui::key::F1 + 1;
constexpr uint32_t kF5 = ui::key::F1 + 4;
}

// El rectángulo con el que se eligen varias filas.
class PanelArchivos::Marco : public ui::View
{
protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        painter.fillRoundedRect(localRect(), 3, tema.highlight.withAlpha(0.18), ui::themeCorners());
        painter.strokeRoundedRect(localRect(), 3, tema.highlight, 1, ui::themeCorners());
    }
};

// El fondo de la lista: recibe lo que se arrastra desde el otro panel, el marco
// de selección y el teclado.
class PanelArchivos::Zona : public ui::Column
{
public:
    explicit Zona(PanelArchivos& panel);
    void crearMarco();
    bool acceptsPointer() const override { return true; }
    bool acceptsFocus() const override { return true; }
    void acabarMarco();

protected:
    void paint(ui::Painter& painter) override;
    void childrenLaidOut() override { colocarMarco(); }
    void pointerPress(const ui::PointerEvent& e) override;
    void pointerMove(const ui::PointerEvent& e) override;
    void pointerRelease(const ui::PointerEvent&) override;
    bool keyPress(const ui::KeyEvent& e) override { return m_panel.tecla(e); }
    bool canDrop(const ui::DropOffer& oferta) const override;
    void dragEnter(const ui::DragEvent&) override { marcar(true); }
    uint32_t dragUpdate(const ui::DragEvent&) override { return ui::CopyAction; }
    void dragLeave() override { marcar(false); }
    uint32_t drop(const ui::DragEvent& e) override;

private:
    void marcar(bool encima)
    {
        m_encima = encima;
        requestPaint();
    }
    void empezarMarco();
    void aplicarMarco();
    void colocarMarco();
    double altoContenido() const { return double(m_panel.m_entradas.size()) * m_panel.m_lista->rowHeight(); }

    PanelArchivos& m_panel;
    Marco* m_marco = nullptr;
    base::Timer m_reloj; // desplaza la lista con el puntero fuera de ella
    std::set<std::string> m_antes;
    std::pair<size_t, size_t> m_tramo;
    ui::PointF m_inicio; // y, dentro de lo desplazado
    ui::PointF m_punta;  // en la zona
    bool m_pulsada = false;
    bool m_enMarco = false;
    bool m_encima = false;
};

class PanelArchivos::Fila : public ui::Row
{
public:
    explicit Fila(PanelArchivos& panel)
        : m_panel(panel)
    {
        setMargins({8, 0, 8, 0});
        setSpacing(8);
        setTracksHover(true);
        m_icono = addChild<ui::Icon>("tx-archivo", 16);
        m_nombre = rotulo(this, {});
        m_nombre->setElide(ui::Label::Elide::Middle);
        m_tamano = rotulo(this, {}, 400, ColorId::DisabledText);
        m_tamano->setLayoutHints(anchoFijo(62));
        m_tamano->setTextAlignment(ui::Label::TextAlignment::Right);
        m_tamano->setFontFeatures({{"tnum", 1}});
        m_fecha = rotulo(this, {}, 400, ColorId::DisabledText);
        m_fecha->setLayoutHints(anchoFijo(82));
        m_fecha->setTextAlignment(ui::Label::TextAlignment::Right);
    }
    void poner(size_t fila, const EntradaDto& e, bool elegida)
    {
        setName("archivo:" + e.nombre);
        setToolTip(e.nombre + "\n" + e.permisos + (e.enlace ? " · enlace" : ""));
        m_fila = fila;
        m_elegida = elegida;
        m_icono->setIconName(e.carpeta ? "tx-carpeta" : "tx-archivo");
        const ColorId suave = elegida ? ColorId::HighlightedText : ColorId::DisabledText;
        if (elegida || !e.carpeta)
            m_icono->setColor(suave);
        else
            m_icono->setColor(ui::accent::blue);
        m_nombre->setText(e.nombre);
        m_nombre->setColor(elegida ? ColorId::HighlightedText : ColorId::Text);
        m_tamano->setText(e.carpeta ? "" : texto::tamano(e.tamano));
        m_tamano->setColor(suave);
        m_fecha->setText(e.modificado);
        m_fecha->setColor(suave);
        requestPaint();
    }
    // Desde el nombre, o desde algo ya elegido, se arrastra. Lo que se pulse en
    // el resto es de la lista: de ahí sale el marco, que sigue aunque esta fila
    // deje de verse.
    bool acceptsPointer() const override { return m_elegida || !m_enHueco; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        if (m_elegida)
            painter.fillRoundedRect(localRect(), tema.smallRadius, tema.highlight, ui::themeCorners());
        else if (m_encima)
            painter.fillRoundedRect(localRect(), tema.smallRadius, tema.text.withAlpha(0.05), ui::themeCorners());
    }
    void hoverChanged() override
    {
        m_encima = isHovered();
        if (!m_encima)
            m_enHueco = false;
        requestPaint();
    }
    void hoverMove(const ui::PointerEvent& e) override
    {
        const ui::RectF n = m_nombre->geometry();
        m_enHueco = e.position.x > n.x + std::min(m_nombre->sizeHint().width, n.width) + 6;
    }
    void pointerPress(const ui::PointerEvent& e) override
    {
        m_inicio = e.position;
        m_pulsada = e.button == ui::MouseButton::Left;
        m_panel.m_zona->setFocus(ui::FocusReason::Mouse);
        if (e.button == ui::MouseButton::Right) {
            const ui::PointF donde = mapToWindow(e.position);
            m_panel.pulsar(m_fila, e);
            m_panel.menu(donde);
        } else {
            m_panel.pulsar(m_fila, e);
        }
    }
    void pointerMove(const ui::PointerEvent& e) override
    {
        if (!m_pulsada || std::hypot(e.position.x - m_inicio.x, e.position.y - m_inicio.y) < 8)
            return;
        m_pulsada = false;
        ui::DragSource origen;
        origen.mimeTypes = {kMime};
        origen.data = [](const std::string&) { return std::string(); };
        origen.context = &m_panel;
        // Se arrastra la propia fila, tal como se ve.
        origen.iconScale = window()->scale();
        origen.icon = grab(origen.iconScale);
        origen.hotSpot = m_inicio;
        startDrag(std::move(origen));
    }
    void pointerRelease(const ui::PointerEvent& e) override
    {
        if (m_pulsada && e.button == ui::MouseButton::Left)
            m_panel.soltar(m_fila, e);
        m_pulsada = false;
    }

private:
    PanelArchivos& m_panel;
    size_t m_fila = 0;
    ui::Icon* m_icono;
    ui::Label* m_nombre;
    ui::Label* m_tamano;
    ui::Label* m_fecha;
    ui::PointF m_inicio;
    bool m_elegida = false;
    bool m_encima = false;
    bool m_pulsada = false;
    bool m_enHueco = false;
};

PanelArchivos::Zona::Zona(PanelArchivos& panel)
    : m_panel(panel)
{
    setLayoutHints(todo());
    setMargins({4, 4, 4, 4});
    setSpacing(0);
    m_reloj.setInterval(std::chrono::milliseconds(16));
    m_reloj.onTimeout = [this] { aplicarMarco(); };
}

// Después de la lista, para quedar encima.
void PanelArchivos::Zona::crearMarco()
{
    m_marco = addChild<Marco>();
    ui::LayoutHints h;
    h.preferredWidth = 0;
    h.preferredHeight = 0; // no quita sitio a la lista
    m_marco->setLayoutHints(h);
    m_marco->setVisible(false);
}

void PanelArchivos::Zona::empezarMarco()
{
    m_enMarco = true;
    m_inicio = {m_punta.x, m_punta.y - m_panel.m_lista->geometry().y + m_panel.m_lista->scrollPosition().y};
    m_tramo = {1, 0};
    m_marco->setVisible(true);
    m_reloj.start();
}

void PanelArchivos::Zona::acabarMarco()
{
    m_enMarco = false;
    m_reloj.stop();
    m_marco->setVisible(false);
}

void PanelArchivos::Zona::aplicarMarco()
{
    if (!m_enMarco)
        return;
    ui::ListView& lista = *m_panel.m_lista;
    const ui::RectF g = lista.geometry();
    const double fuera = m_punta.y < g.y ? m_punta.y - g.y : std::max(0.0, m_punta.y - g.bottom());
    if (fuera != 0) {
        const double tope = std::max(0.0, altoContenido() - g.height);
        const double y = lista.scrollPosition().y + std::clamp(fuera / 3, -24.0, 24.0);
        lista.setScrollPosition({0, std::clamp(y, 0.0, tope)});
    }
    colocarMarco();

    const double punta = std::clamp(m_punta.y, g.y, g.bottom()) - g.y + lista.scrollPosition().y;
    const double arriba = std::max(0.0, std::min(m_inicio.y, punta));
    const double abajo = std::min(altoContenido(), std::max(m_inicio.y, punta));
    std::pair<size_t, size_t> tramo {1, 0}; // ninguna
    if (arriba < abajo) {
        tramo.first = size_t(arriba / lista.rowHeight());
        tramo.second = std::min(size_t(abajo / lista.rowHeight()), m_panel.m_entradas.size() - 1);
    }
    if (tramo == m_tramo)
        return;
    m_tramo = tramo;
    if (tramo.first > tramo.second) {
        m_panel.m_elegidas = m_antes;
        m_panel.refrescar();
    } else if (m_inicio.y > punta) {
        m_panel.elegirTramo(tramo.second, tramo.first, m_antes);
    } else {
        m_panel.elegirTramo(tramo.first, tramo.second, m_antes);
    }
}

void PanelArchivos::Zona::colocarMarco()
{
    if (!m_enMarco)
        return;
    const ui::RectF g = m_panel.m_lista->geometry();
    const double inicio = std::clamp(m_inicio.y + g.y - m_panel.m_lista->scrollPosition().y, g.y, g.bottom());
    const double y = std::clamp(m_punta.y, g.y, g.bottom());
    const double x = std::clamp(m_punta.x, g.x, g.right());
    m_marco->setGeometry({std::min(m_inicio.x, x), std::min(inicio, y), std::abs(m_inicio.x - x), std::abs(inicio - y)});
}

void PanelArchivos::Zona::paint(ui::Painter& painter)
{
    const ui::Theme& tema = ui::Theme::current();
    painter.fillRoundedRect(localRect(), tema.bigRadius, tema.secondBackground, ui::themeCorners());
    if (m_encima)
        painter.strokeRoundedRect(localRect(), tema.bigRadius, tema.highlight, 2, ui::themeCorners());
}

void PanelArchivos::Zona::pointerPress(const ui::PointerEvent& e)
{
    setFocus(ui::FocusReason::Mouse);
    m_pulsada = e.button == ui::MouseButton::Left && !m_panel.m_entradas.empty();
    m_punta = e.position;
    const bool suma = m_pulsada && e.modifiers & (ui::ControlModifier | ui::ShiftModifier);
    m_antes = suma ? m_panel.m_elegidas : std::set<std::string>();

    const ui::RectF g = m_panel.m_lista->geometry();
    const double y = e.position.y - g.y + m_panel.m_lista->scrollPosition().y;
    if (g.contains(e.position) && y >= 0 && y < altoContenido()) {
        m_panel.pulsar(size_t(y / m_panel.m_lista->rowHeight()), e);
    } else {
        m_panel.m_elegidas = m_antes;
        m_panel.refrescar();
    }
    if (e.button == ui::MouseButton::Right)
        m_panel.menu(mapToWindow(e.position));
}

void PanelArchivos::Zona::pointerMove(const ui::PointerEvent& e)
{
    if (!m_enMarco) {
        if (!m_pulsada || std::hypot(e.position.x - m_punta.x, e.position.y - m_punta.y) < 4)
            return;
        empezarMarco();
    }
    m_punta = e.position;
    aplicarMarco();
}

void PanelArchivos::Zona::pointerRelease(const ui::PointerEvent&)
{
    m_pulsada = false;
    if (m_enMarco)
        acabarMarco();
}

bool PanelArchivos::Zona::canDrop(const ui::DropOffer& oferta) const
{
    const ui::DragSource* origen = oferta.localSource();
    if (!origen && m_panel.alSoltar && oferta.hasMimeType(kLista))
        return !m_panel.m_carpeta.empty();
    return oferta.hasMimeType(kMime) && origen && origen->context != &m_panel && !m_panel.m_carpeta.empty();
}

uint32_t PanelArchivos::Zona::drop(const ui::DragEvent& e)
{
    marcar(false);
    if (!e.offer->localSource()) {
        e.offer->read(kLista, [panel = &m_panel](const std::string& lista) {
            std::vector<std::string> rutas;
            for (const std::string& url : base::url::parseUriList(lista)) {
                auto r = base::url::toLocalFile(url);
                while (r && r->size() > 1 && r->ends_with('/'))
                    r->pop_back();
                if (r && r->size() > 1)
                    rutas.push_back(*r);
            }
            if (panel->alSoltar)
                panel->alSoltar(rutas);
        });
        return ui::CopyAction;
    }
    luego([panel = &m_panel] {
        if (panel->alRecibir)
            panel->alRecibir();
    });
    return ui::CopyAction;
}

// El nombre de una columna: se pulsa para ordenar por ella.
class PanelArchivos::Titulo : public ui::Row
{
public:
    Titulo(const std::string& texto, bool derecha)
        : m_nombre(texto)
        , m_derecha(derecha)
    {
        m_texto = rotulo(this, texto, 500, ColorId::DisabledText);
        m_texto->setFontSize(11);
        if (derecha)
            m_texto->setTextAlignment(ui::Label::TextAlignment::Right);
    }
    std::function<void()> alPulsar;
    void poner(bool elegida, bool alReves)
    {
        const std::string flecha = alReves ? "↓" : "↑";
        m_texto->setText(!elegida ? m_nombre : m_derecha ? flecha + " " + m_nombre : m_nombre + " " + flecha);
        m_texto->setColor(elegida ? ColorId::Text : ColorId::DisabledText);
    }
    bool acceptsPointer() const override { return true; }

protected:
    void pointerRelease(const ui::PointerEvent& e) override
    {
        if (e.button == ui::MouseButton::Left && localRect().contains(e.position) && alPulsar)
            alPulsar();
    }

private:
    std::string m_nombre;
    bool m_derecha;
    ui::Label* m_texto;
};

// La fila del buscador, con las teclas que el campo no usa.
class PanelArchivos::Buscador : public ui::Row
{
public:
    explicit Buscador(PanelArchivos& panel)
        : m_panel(panel)
    {
        setLayoutHints(ancho());
    }

protected:
    bool keyPress(const ui::KeyEvent& e) override
    {
        if (e.key == ui::key::Escape) {
            m_panel.cerrarBuscador();
            return true;
        }
        if (e.key != ui::key::Down)
            return false;
        m_panel.m_zona->setFocus();
        return m_panel.tecla(e);
    }

private:
    PanelArchivos& m_panel;
};

// La ruta de la carpeta: se pulsa para escribir otra.
class PanelArchivos::Ruta : public ui::Row
{
public:
    explicit Ruta(PanelArchivos& panel)
        : m_panel(panel)
    {
        setLayoutHints(ancho());
        setMargins({6, 4, 6, 4});
        setToolTip("Ir a otra carpeta");
        m_texto = rotulo(this, {}, 500);
        m_texto->setElide(ui::Label::Elide::Middle);
    }
    ui::Label* texto() const { return m_texto; }
    bool acceptsPointer() const override { return !m_panel.m_carpeta.empty(); }

protected:
    void paint(ui::Painter& painter) override
    {
        if (m_encima)
            painter.fillRoundedRect(localRect(), ui::Theme::current().smallRadius,
                                    ui::Theme::current().text.withAlpha(0.06), ui::themeCorners());
    }
    void pointerEnter() override { m_encima = true; requestPaint(); }
    void pointerLeave() override { m_encima = false; requestPaint(); }
    void pointerRelease(const ui::PointerEvent& e) override
    {
        if (e.button == ui::MouseButton::Left && localRect().contains(e.position) && m_panel.alIr)
            m_panel.alIr();
    }

private:
    PanelArchivos& m_panel;
    ui::Label* m_texto;
    bool m_encima = false;
};

PanelArchivos::PanelArchivos(const std::string& nombre, const std::string& accion)
    : m_accion(accion)
{
    setName(nombre);
    ui::LayoutHints h = todo();
    h.preferredWidth = 0; // los dos lados, a partes iguales
    setLayoutHints(h);
    setSpacing(8);
    m_encabezado = addChild<ui::Row>();
    m_encabezado->setLayoutHints(ancho());

    auto* barra = addChild<ui::Row>();
    barra->setLayoutHints(ancho());
    barra->setSpacing(2);
    m_arriba = barra->addChild<BotonIcono>("tx-subir-nivel", "Carpeta superior");
    m_arriba->setName(nombre + ":arriba");
    m_arriba->alPulsar = [this] {
        if (alAbrir)
            alAbrir(ruta::padre(m_carpeta));
    };
    auto* ruta = barra->addChild<Ruta>(*this);
    ruta->setName(nombre + ":ir");
    m_ruta = ruta->texto();
    m_ruta->setName(nombre + ":ruta");
    m_buscar = barra->addChild<BotonIcono>("tx-buscar", "Buscar en esta carpeta (Ctrl+F)");
    m_buscar->setName(nombre + ":buscar");
    m_buscar->alPulsar = [this] { m_filaBuscador->isVisible() ? cerrarBuscador() : abrirBuscador(); };
    m_verOcultos = barra->addChild<BotonIcono>("tx-ocultos", "Archivos ocultos (Ctrl+H)");
    m_verOcultos->setName(nombre + ":ocultos");
    m_verOcultos->alPulsar = [this] {
        if (alOcultos)
            alOcultos();
    };
    m_nueva = barra->addChild<BotonIcono>("tx-carpeta-nueva", "Nueva carpeta");
    m_nueva->setName(nombre + ":nueva");
    m_nueva->alPulsar = [this] {
        if (alCrearCarpeta)
            alCrearCarpeta();
    };
    m_recargar = barra->addChild<BotonIcono>("tx-actualizar", "Actualizar");
    m_recargar->alPulsar = [this] {
        if (alAbrir)
            alAbrir(m_carpeta);
    };

    m_filaBuscador = addChild<Buscador>(*this);
    m_filaBuscador->setVisible(false);
    m_buscador = m_filaBuscador->addChild<ui::SearchField>("Buscar por nombre");
    m_buscador->setName(nombre + ":filtro");
    m_buscador->setLayoutHints(ancho());
    m_buscador->onTextChanged = [this] { mostrar(); };
    m_buscador->onAccepted = [this] { m_zona->setFocus(); };

    auto* titulos = addChild<ui::Row>();
    titulos->setLayoutHints(ancho());
    titulos->setMargins({12, 0, 12, 0});
    titulos->setSpacing(8);
    m_titulos = {titulos->addChild<Titulo>("Nombre", false), titulos->addChild<Titulo>("Tamaño", true),
                 titulos->addChild<Titulo>("Fecha", true)};
    m_titulos[0]->setLayoutHints(ancho());
    m_titulos[1]->setLayoutHints(anchoFijo(62));
    m_titulos[2]->setLayoutHints(anchoFijo(82));
    for (size_t i = 0; i < 3; ++i) {
        m_titulos[i]->setName(nombre + ":orden:" + std::to_string(i));
        // El tamaño y la fecha, primero lo más grande y lo más nuevo.
        m_titulos[i]->alPulsar = [this, o = Orden(i)] { ordenar(o, m_orden == o ? !m_alReves : o != Orden::Nombre); };
    }

    auto* zona = addChild<Zona>(*this);
    zona->setName(nombre + ":zona");
    m_zona = zona;
    auto* hueco = zona->addChild<ui::Column>();
    hueco->setLayoutHints(ancho());
    hueco->setMargins({12, 24, 12, 0});
    m_hueco = hueco;
    m_aviso = rotulo(hueco, {}, 400, ColorId::DisabledText);
    m_aviso->setName(nombre + ":aviso");
    m_aviso->setWrap(true);
    m_aviso->setTextAlignment(ui::Label::TextAlignment::Center);
    m_lista = zona->addChild<ui::ListView>();
    m_lista->setLayoutHints(todo());
    m_lista->setRowHeight(30);
    m_lista->createItem = [this] { return std::make_unique<Fila>(*this); };
    m_lista->bindItem = [this](ui::View* v, size_t i) {
        static_cast<Fila*>(v)->poner(i, m_entradas[i], m_elegidas.contains(m_entradas[i].nombre));
    };
    zona->crearMarco();

    auto* abajo = addChild<ui::Row>();
    abajo->setLayoutHints(ancho());
    m_cuenta = rotulo(abajo, {}, 400, ColorId::DisabledText);
    m_cuenta->setName(nombre + ":cuenta");
    m_cuenta->setElide(ui::Label::Elide::Right);
    m_boton = abajo->addChild<ui::DialogButton>(accion, true);
    m_boton->setName(nombre + ":transferir");
    m_boton->onClicked = [this] {
        if (alTransferir)
            alTransferir(seleccion());
    };
    setAviso({});
}

void PanelArchivos::setCarpeta(const std::string& carpeta, const ListadoDto& listado)
{
    const bool otra = carpeta != m_carpeta;
    m_zona->acabarMarco();
    m_carpeta = carpeta;
    m_todas = listado.entradas;
    m_mensaje = listado.error;
    m_ruta->setText(carpeta);
    if (otra) {
        m_elegidas.clear();
        m_ancla = m_actual = 0;
        m_filaBuscador->setVisible(false);
        m_buscar->setMarcado(false);
        m_buscador->setText({}); // vuelve a mostrar, si había algo
    }
    mostrar();
    if (otra)
        m_lista->setScrollPosition({0, 0});
}

void PanelArchivos::ordenar(Orden orden, bool alReves)
{
    m_orden = orden;
    m_alReves = alReves;
    mostrar();
}

void PanelArchivos::setOcultos(bool mostrarlos)
{
    m_mostrarOcultos = mostrarlos;
    m_verOcultos->setMarcado(mostrarlos);
    mostrar();
}

void PanelArchivos::abrirBuscador()
{
    if (m_carpeta.empty())
        return;
    m_filaBuscador->setVisible(true);
    m_buscar->setMarcado(true);
    m_buscador->setFocus();
    m_buscador->selectAll();
}

void PanelArchivos::cerrarBuscador()
{
    m_filaBuscador->setVisible(false);
    m_buscar->setMarcado(false);
    m_buscador->setText({});
    m_zona->setFocus();
}

void PanelArchivos::mostrar()
{
    m_zona->acabarMarco();
    const auto nombreEn = [this](size_t i) { return i < m_entradas.size() ? m_entradas[i].nombre : std::string(); };
    const std::string ancla = nombreEn(m_ancla), actual = nombreEn(m_actual);
    const std::string busca = texto::recortar(m_buscador->text());
    m_ocultas = 0;
    m_entradas.clear();
    for (const EntradaDto& e : m_todas) {
        const bool oculta = !m_mostrarOcultos && e.nombre.starts_with('.');
        m_ocultas += oculta;
        if (!oculta && (busca.empty() || texto::contiene(e.nombre, busca)))
            m_entradas.push_back(e);
    }
    static const base::Collator orden = [] {
        base::Collator c;
        c.setNumericMode(true);
        c.setCaseSensitive(false);
        return c;
    }();
    std::ranges::stable_sort(m_entradas, [this](const EntradaDto& a, const EntradaDto& b) {
        if (a.carpeta != b.carpeta)
            return a.carpeta;
        if (m_orden == Orden::Tamano && !a.carpeta && a.tamano != b.tamano)
            return (a.tamano < b.tamano) != m_alReves;
        if (m_orden == Orden::Fecha && a.cuando != b.cuando)
            return (a.cuando < b.cuando) != m_alReves;
        // Los ocultos, al final.
        if (a.nombre.starts_with('.') != b.nombre.starts_with('.'))
            return b.nombre.starts_with('.');
        return m_orden == Orden::Nombre && m_alReves ? orden(b.nombre, a.nombre) : orden(a.nombre, b.nombre);
    });
    std::set<std::string> siguen;
    m_ancla = m_actual = 0;
    for (size_t i = 0; i < m_entradas.size(); ++i) {
        const std::string& n = m_entradas[i].nombre;
        if (m_elegidas.contains(n))
            siguen.insert(n);
        if (n == ancla)
            m_ancla = i;
        if (n == actual)
            m_actual = i;
    }
    m_elegidas = std::move(siguen);
    for (size_t i = 0; i < m_titulos.size(); ++i)
        m_titulos[i]->poner(size_t(m_orden) == i, m_alReves);
    m_aviso->setText(!m_mensaje.empty() || m_carpeta.empty() ? m_mensaje
                     : !m_entradas.empty()                    ? ""
                     : !busca.empty()                         ? "Nada coincide con «" + busca + "»"
                     : m_ocultas > 0                          ? "Aquí solo hay archivos ocultos"
                                                              : "Carpeta vacía");
    m_hueco->setVisible(!m_aviso->text().empty());
    m_lista->setRowCount(m_entradas.size());
    refrescar();
}

void PanelArchivos::setAviso(const std::string& aviso, bool reintentar)
{
    setCarpeta({}, {});
    m_mensaje = aviso;
    mostrar();
    m_recargar->setEnabled(reintentar);
}

void PanelArchivos::refrescar()
{
    m_lista->reload();
    const size_t n = m_elegidas.size();
    std::string cuenta;
    if (n > 0) {
        uint64_t bytes = 0;
        bool archivos = false;
        for (const EntradaDto& e : elegidas()) {
            bytes += e.carpeta ? 0 : e.tamano;
            archivos |= !e.carpeta;
        }
        cuenta = std::to_string(n) + (n == 1 ? " elegido" : " elegidos") + (archivos ? " · " + texto::tamano(bytes) : "");
    } else if (!m_carpeta.empty()) {
        cuenta = std::to_string(m_entradas.size()) + (m_entradas.size() == 1 ? " elemento" : " elementos");
        if (m_ocultas > 0)
            cuenta += " · " + std::to_string(m_ocultas) + (m_ocultas == 1 ? " oculto" : " ocultos");
    }
    m_cuenta->setText(cuenta);
    m_boton->setEnabled(n > 0);
    m_arriba->setEnabled(!m_carpeta.empty() && m_carpeta != "/");
    m_nueva->setEnabled(!m_carpeta.empty());
    m_buscar->setEnabled(!m_carpeta.empty());
    m_recargar->setEnabled(!m_carpeta.empty());
}

std::vector<EntradaDto> PanelArchivos::elegidas() const
{
    std::vector<EntradaDto> r;
    for (const EntradaDto& e : m_entradas) {
        if (m_elegidas.contains(e.nombre))
            r.push_back(e);
    }
    return r;
}

void PanelArchivos::abrir(const EntradaDto& e)
{
    if (!e.carpeta && alAbrirArchivo)
        alAbrirArchivo(e);
    else if (e.carpeta && alAbrir)
        alAbrir(ruta::unir(m_carpeta, e.nombre));
}

void PanelArchivos::pulsar(size_t fila, const ui::PointerEvent& e)
{
    if (fila >= m_entradas.size())
        return;
    const EntradaDto entrada = m_entradas[fila];
    constexpr uint32_t kVarias = ui::ShiftModifier | ui::ControlModifier;
    if (e.button == ui::MouseButton::Left && e.clickCount == 2 && !(e.modifiers & kVarias)) {
        abrir(entrada);
        return;
    }
    if (e.modifiers & ui::ShiftModifier && e.button == ui::MouseButton::Left) {
        elegirTramo(m_ancla, fila);
        return;
    }
    m_actual = fila;
    if (e.modifiers & ui::ControlModifier && e.button == ui::MouseButton::Left) {
        if (!m_elegidas.erase(entrada.nombre))
            m_elegidas.insert(entrada.nombre);
        m_ancla = fila;
    } else if (!m_elegidas.contains(entrada.nombre)) {
        m_elegidas = {entrada.nombre};
        m_ancla = fila;
    }
    refrescar();
}

void PanelArchivos::elegirTramo(size_t ancla, size_t fila, std::set<std::string> antes)
{
    if (m_entradas.empty())
        return;
    m_ancla = std::min(ancla, m_entradas.size() - 1);
    m_actual = std::min(fila, m_entradas.size() - 1);
    m_elegidas = std::move(antes);
    for (size_t i = std::min(m_ancla, m_actual); i <= std::max(m_ancla, m_actual); ++i)
        m_elegidas.insert(m_entradas[i].nombre);
    refrescar();
}

void PanelArchivos::elegirTodo()
{
    for (const EntradaDto& e : m_entradas)
        m_elegidas.insert(e.nombre);
    refrescar();
}

bool PanelArchivos::tecla(const ui::KeyEvent& e)
{
    if (m_carpeta.empty())
        return false;
    const bool mayus = e.modifiers & ui::ShiftModifier;
    const uint32_t otras = e.modifiers & ~uint32_t(ui::ShiftModifier);
    if (otras == ui::ControlModifier && !mayus && (e.key | 0x20) == ui::key::letter('a')) {
        elegirTodo();
        return true;
    }
    if (otras == ui::ControlModifier && !mayus && (e.key | 0x20) == ui::key::letter('f')) {
        abrirBuscador();
        return true;
    }
    if (otras == ui::ControlModifier && !mayus && (e.key | 0x20) == ui::key::letter('h')) {
        if (alOcultos)
            alOcultos();
        return true;
    }
    if (otras & (ui::ControlModifier | ui::AltModifier | ui::SuperModifier))
        return false;

    const std::vector<std::string> nombres = seleccion();
    switch (e.key) {
    case ui::key::Escape:
        if (nombres.empty()) {
            if (!m_filaBuscador->isVisible())
                return false;
            cerrarBuscador();
            return true;
        }
        m_elegidas.clear();
        refrescar();
        return true;
    case ui::key::BackSpace:
        if (m_carpeta != "/" && alAbrir)
            alAbrir(ruta::padre(m_carpeta));
        return true;
    case kF5:
        if (alAbrir)
            alAbrir(m_carpeta);
        return true;
    case kF2:
        if (nombres.size() == 1 && alRenombrar)
            alRenombrar(nombres.front());
        return true;
    case ui::key::Delete:
        if (!nombres.empty() && alEliminar)
            alEliminar(nombres);
        return true;
    case ui::key::Return:
    case ui::key::KeypadEnter: {
        if (const auto cuales = elegidas(); cuales.size() == 1)
            abrir(cuales.front());
        return true;
    }
    default:
        break;
    }

    if (m_entradas.empty())
        return false;
    const long ultima = long(m_entradas.size()) - 1;
    const long pagina = std::max(1L, long(m_lista->geometry().height / m_lista->rowHeight()) - 1);
    long fila = std::min(long(m_actual), ultima);
    switch (e.key) {
    case ui::key::Up: fila = nombres.empty() ? fila : fila - 1; break;
    case ui::key::Down: fila = nombres.empty() ? fila : fila + 1; break;
    case ui::key::PageUp: fila -= pagina; break;
    case ui::key::PageDown: fila += pagina; break;
    case ui::key::Home: fila = 0; break;
    case ui::key::End: fila = ultima; break;
    default: return false;
    }
    fila = std::clamp(fila, 0L, ultima);
    elegirTramo(mayus ? m_ancla : size_t(fila), size_t(fila));
    m_lista->scrollToRow(size_t(fila));
    return true;
}

// Pulsar una de varias elegidas las conserva por si se arrastran; al soltar sin
// arrastrar, queda solo esa.
void PanelArchivos::soltar(size_t fila, const ui::PointerEvent& e)
{
    if (fila >= m_entradas.size() || e.modifiers & (ui::ShiftModifier | ui::ControlModifier) || m_elegidas.size() < 2)
        return;
    m_elegidas = {m_entradas[fila].nombre};
    m_ancla = fila;
    refrescar();
}

void PanelArchivos::menu(ui::PointF donde)
{
    if (m_carpeta.empty())
        return;
    m_menu.clear();
    const std::vector<std::string> nombres = seleccion();
    if (!nombres.empty()) {
        if (nombres.size() == 1)
            m_menu.addItem("Abrir", [this, e = elegidas().front()] { abrir(e); });
        m_menu.addItem(m_accion, [this, nombres] {
            if (alTransferir)
                alTransferir(nombres);
        });
        m_menu.addSeparator();
        if (nombres.size() == 1)
            m_menu.addItem("Renombrar…", [this, n = nombres.front()] {
                if (alRenombrar)
                    alRenombrar(n);
            });
        m_menu.addItem("Permisos…", [this, cuales = elegidas()] {
            if (alPermisos)
                alPermisos(cuales);
        });
        m_menu.addItem("Eliminar…", [this, nombres] {
            if (alEliminar)
                alEliminar(nombres);
        });
        m_menu.addSeparator();
    }
    if (!m_entradas.empty())
        m_menu.addItem("Seleccionar todo", [this] { elegirTodo(); });
    m_menu.addItem("Ir a la carpeta…", [this] {
        if (alIr)
            alIr();
    });
    m_menu.addItem("Nueva carpeta…", [this] {
        if (alCrearCarpeta)
            alCrearCarpeta();
    });
    m_menu.popup(window(), donde);
}

class PaginaArchivos::FilaCola : public ui::Row
{
public:
    explicit FilaCola(const TransferenciaDto& t)
    {
        setLayoutHints(ancho());
        setSpacing(10);
        setName("transferencia:" + std::to_string(t.id));
        const bool sube = t.sentido == Sentido::Subida;
        addChild<ui::Icon>(sube ? "tx-subida" : "tx-bajada", 16)->setColor(sube ? ui::accent::blue : ui::accent::green);
        auto* n = rotulo(this, ruta::nombre(t.origen) + (sube ? "  →  " : "  ←  ") + t.servidor);
        n->setElide(ui::Label::Elide::Middle);
        m_barra = addChild<ui::ProgressBar>();
        m_barra->setLayoutHints(anchoFijo(120));
        m_estado = rotulo(this, {}, 400, ColorId::DisabledText);
        m_estado->setName("transferencia:estado:" + std::to_string(t.id));
        m_estado->setLayoutHints(anchoFijo(270));
        m_estado->setElide(ui::Label::Elide::Right);
        m_estado->setTextAlignment(ui::Label::TextAlignment::Right);
        m_estado->setFontFeatures({{"tnum", 1}});
        m_cancelar = addChild<BotonIcono>("tx-cerrar", "Cancelar", 22);
        m_cancelar->setName("transferencia:cancelar:" + std::to_string(t.id));
        m_reintentar = addChild<BotonIcono>("tx-actualizar", "Intentar otra vez", 22);
        m_reintentar->setName("transferencia:reintentar:" + std::to_string(t.id));
    }
    void poner(const TransferenciaDto& t)
    {
        const bool viva = t.fase == FaseTransferencia::EnCola || t.fase == FaseTransferencia::Activa;
        m_barra->setValue(t.fase == FaseTransferencia::Lista ? 1 : t.total ? double(t.hechos) / double(t.total) : 0);
        const bool mal = t.fase == FaseTransferencia::Cancelada || t.fase == FaseTransferencia::Fallida;
        m_cancelar->setVisible(!mal);
        m_cancelar->setEnabled(viva);
        m_reintentar->setVisible(mal);
        setToolTip(t.origen + "\n→ " + t.destino + (t.error.empty() ? "" : "\n\n" + t.error));
        std::string s;
        if (t.fase != FaseTransferencia::Activa)
            m_medidor = {};
        else
            m_medidor.anotar(t.hechos);
        switch (t.fase) {
        case FaseTransferencia::EnCola: s = "En cola"; break;
        case FaseTransferencia::Activa: {
            if (t.total == 0) { // todavía mira cuánto hay
                s = "Preparando…";
                break;
            }
            s = texto::tamano(t.hechos) + " de " + texto::tamano(t.total);
            if (const double v = velocidad(); v > 0)
                s += " · " + texto::tamano(uint64_t(v)) + "/s · " + texto::duracion(double(t.total - std::min(t.hechos, t.total)) / v);
            break;
        }
        case FaseTransferencia::Lista: s = "Completada"; break;
        case FaseTransferencia::Cancelada: s = "Cancelada"; break;
        case FaseTransferencia::Fallida: s = t.error; break;
        }
        m_estado->setText(s);
    }
    double velocidad() const { return m_medidor.velocidad(); }
    BotonIcono& cancelar() { return *m_cancelar; }
    BotonIcono& reintentar() { return *m_reintentar; }
    bool acceptsPointer() const override { return true; } // para su ayuda

private:
    Medidor m_medidor;
    ui::ProgressBar* m_barra;
    ui::Label* m_estado;
    BotonIcono* m_cancelar;
    BotonIcono* m_reintentar;
};

PaginaArchivos::PaginaArchivos()
{
    auto* paneles = addChild<ui::Row>();
    paneles->setLayoutHints(todo());
    paneles->setMargins({20, 6, 20, 12});
    paneles->setSpacing(16);
    m_local = paneles->addChild<PanelArchivos>("local", "Subir");
    auto* titulo = rotulo(&m_local->encabezado(), "Este equipo", 600);
    titulo->setFontSize(15);
    m_remoto = paneles->addChild<PanelArchivos>("remoto", "Descargar");
    m_servidor = m_remoto->encabezado().addChild<ui::ComboBox>();
    m_servidor->setName("remoto:servidor");
    m_servidor->setLayoutHints(ancho());
    m_servidor->onActivated = [this](int i) {
        if (alElegirServidor && i >= 0 && i < int(m_ids.size()) && m_ids[size_t(i)] != 0)
            alElegirServidor(m_ids[size_t(i)]);
    };
    // La misma altura que la lista de servidores, para que los paneles coincidan.
    ui::LayoutHints igual = ancho();
    igual.preferredHeight = m_servidor->sizeHint().height;
    m_local->encabezado().setLayoutHints(igual);

    m_cola = addChild<ui::Column>();
    m_cola->setName("cola");
    m_cola->setLayoutHints(ancho());
    m_cola->setMargins({20, 0, 20, 16});
    m_cola->setSpacing(6);
    auto* arriba = m_cola->addChild<ui::Row>();
    arriba->setLayoutHints(ancho());
    arriba->setSpacing(10);
    rotulo(arriba, "Transferencias", 600)->setLayoutHints({});
    m_resumen = rotulo(arriba, {}, 400, ColorId::DisabledText);
    m_resumen->setName("cola:resumen");
    m_reloj.setInterval(std::chrono::seconds(1));
    m_reloj.onTimeout = [this] { setTransferencias(std::vector(m_transferencias)); };
    auto* limpiar = arriba->addChild<ui::Button>("Limpiar");
    limpiar->setName("cola:limpiar");
    limpiar->onClicked = [this] {
        if (alLimpiar)
            alLimpiar();
    };
    auto* vista = m_cola->addChild<ui::ScrollView>();
    ui::LayoutHints alto = ancho();
    alto.preferredHeight = 104;
    vista->setLayoutHints(alto);
    m_filas = vista->setContent<ui::Column>();
    m_filas->setSpacing(4);
    m_filas->setMargins({0, 0, 10, 0});
    m_cola->setVisible(false);
}

void PaginaArchivos::setServidores(const std::vector<ServidorDto>& servidores, int64_t elegido)
{
    m_ids.clear();
    std::vector<std::string> nombres;
    int actual = 0;
    // Mientras no se elija uno; la lista siempre enseña algo como elegido.
    if (std::ranges::find(servidores, elegido, &ServidorDto::id) == servidores.end()) {
        m_ids.push_back(0);
        nombres.push_back(servidores.empty() ? "Aún no hay servidores" : "Elige un servidor");
    }
    for (const ServidorDto& s : servidores) {
        if (s.id == elegido)
            actual = int(m_ids.size());
        m_ids.push_back(s.id);
        nombres.push_back(s.nombre());
    }
    m_servidor->setItems(nombres);
    m_servidor->setCurrentIndex(actual);
    m_servidor->setEnabled(!servidores.empty());
}

void PaginaArchivos::setOcultos(bool mostrar)
{
    m_local->setOcultos(mostrar);
    m_remoto->setOcultos(mostrar);
}

void PaginaArchivos::resumir()
{
    double velocidad = 0;
    int activas = 0, esperan = 0;
    for (const TransferenciaDto& t : m_transferencias) {
        activas += t.fase == FaseTransferencia::Activa;
        esperan += t.fase == FaseTransferencia::EnCola;
        if (t.fase == FaseTransferencia::Activa)
            velocidad += m_porId.at(t.id)->velocidad();
    }
    std::string s;
    if (activas + esperan > 0)
        s = std::to_string(activas) + " en marcha" + (esperan ? ", " + std::to_string(esperan) + " en cola" : "")
            + (velocidad > 0 ? " · " + texto::tamano(uint64_t(velocidad)) + "/s" : "");
    m_resumen->setText(s);
    if (activas == 0)
        m_reloj.stop();
    else if (!m_reloj.isActive())
        m_reloj.start();
}

void PaginaArchivos::setTransferencias(const std::vector<TransferenciaDto>& transferencias)
{
    m_transferencias = transferencias;
    // Las filas se conservan: llegan avances varias veces por segundo.
    std::erase_if(m_porId, [&](const auto& par) {
        if (std::ranges::find(transferencias, par.first, &TransferenciaDto::id) != transferencias.end())
            return false;
        m_filas->takeChild(par.second);
        return true;
    });
    for (const TransferenciaDto& t : transferencias) {
        FilaCola*& fila = m_porId[t.id];
        if (!fila) {
            fila = m_filas->addChild<FilaCola>(t);
            fila->cancelar().alPulsar = [this, id = t.id] {
                if (alCancelar)
                    alCancelar(id);
            };
            fila->reintentar().alPulsar = [this, id = t.id] {
                if (alReintentar)
                    alReintentar(id);
            };
        }
        fila->poner(t);
    }
    resumir();
    m_cola->setVisible(!transferencias.empty());
}
