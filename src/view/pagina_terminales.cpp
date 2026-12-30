#include "view/pagina_terminales.h"

#include <algorithm>

#include "util/texto.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

class VistaSesion::Aviso : public ui::Column
{
public:
    Aviso()
    {
        setName("sesion:aviso");
        setMargins({20, 18, 20, 18});
        setSpacing(12);
        m_ocupado = addChild<ui::BusyIndicator>();
        ui::LayoutHints centro;
        centro.alignment = ui::Alignment::Center;
        m_ocupado->setLayoutHints(centro);
        m_titulo = rotulo(this, {}, 600);
        m_titulo->setName("sesion:titulo");
        m_titulo->setTextAlignment(ui::Label::TextAlignment::Center);
        m_detalle = rotulo(this, {}, 400, ColorId::DisabledText);
        m_detalle->setTextAlignment(ui::Label::TextAlignment::Center);
        m_detalle->setWrap(true);
        auto* botones = addChild<ui::Row>();
        botones->setLayoutHints(ancho());
        botones->setSpacing(10);
        cerrar = botones->addChild<ui::DialogButton>("Cerrar");
        cerrar->setName("sesion:cerrar");
        cerrar->setLayoutHints(ancho());
        reconectar = botones->addChild<ui::DialogButton>("Reconectar", true);
        reconectar->setName("sesion:reconectar");
        reconectar->setLayoutHints(ancho());
    }
    void poner(const std::string& servidor, const EstadoSesionDto& e)
    {
        const bool conectando = e.fase == FaseSesion::Conectando;
        m_ocupado->setVisible(conectando);
        m_ocupado->setRunning(conectando);
        reconectar->setVisible(!conectando);
        cerrar->setText(conectando ? "Cancelar" : "Cerrar");
        m_titulo->setText(e.fase == FaseSesion::Error ? "No se pudo conectar" : conectando ? servidor : "Desconectado");
        m_detalle->setText(e.mensaje);
        setVisible(e.fase != FaseSesion::Conectada);
    }
    ui::DialogButton* cerrar;
    ui::DialogButton* reconectar;
    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        painter.drawShadow(localRect(), tema.hugeRadius, 14, ui::Color::rgb(0).withAlpha(0.3), {0, 4});
        painter.fillRoundedRect(localRect(), tema.hugeRadius, tema.secondBackground, ui::themeCorners());
    }
    ui::RectF visualRect() const override { return localRect().adjusted(-42, -42, 42, 46); }

private:
    ui::BusyIndicator* m_ocupado;
    ui::Label* m_titulo;
    ui::Label* m_detalle;
};

VistaSesion::VistaSesion(const std::string& servidor)
    : m_servidor(servidor)
    , m_terminal(addChild<VistaTerminal>())
    , m_aviso(addChild<Aviso>())
{
    m_terminal->setName("terminal");
    m_aviso->reconectar->onClicked = [this] {
        if (alReconectar)
            alReconectar();
    };
    m_aviso->cerrar->onClicked = [this] {
        if (alCerrar)
            alCerrar();
    };
    m_terminal->alMenu = [this](ui::PointF donde) {
        m_menu.clear();
        const size_t copiar = m_menu.addItem("Copiar", [this] { m_terminal->copiar(); }, "Ctrl+Shift+C");
        m_menu.setItemEnabled(copiar, !m_terminal->seleccion().empty());
        m_menu.addItem("Pegar", [this] { m_terminal->pegar(); }, "Ctrl+Shift+V");
        m_menu.popup(window(), donde);
    };
}

void VistaSesion::setEstado(const EstadoSesionDto& estado)
{
    m_aviso->poner(m_servidor, estado);
    requestLayout();
}

void VistaSesion::layout()
{
    const ui::RectF r = localRect();
    m_terminal->setGeometry(r);
    const double w = std::min(320.0, r.width - 24);
    const double h = m_aviso->heightForWidth(w);
    m_aviso->setGeometry({(r.width - w) / 2, std::max(12.0, (r.height - h) / 2), w, h});
}

namespace {

// Una vista sobre otra, todas del tamaño del hueco.
class Pila : public ui::View
{
protected:
    void layout() override
    {
        for (const auto& hijo : children())
            hijo->setGeometry(localRect());
    }
};

} // namespace

PaginaTerminales::PaginaTerminales()
{
    m_arriba = addChild<ui::Row>();
    m_arriba->setLayoutHints(ancho());
    m_arriba->setSpacing(8);
    m_arriba->setMargins({12, 0, 12, 8});
    m_barra = m_arriba->addChild<ui::WindowTabBar>();
    m_barra->setName("pestanas");
    m_barra->setLayoutHints(ancho());
    m_barra->onCurrentChanged = [this](int i) { mostrar(i); };
    // Después: la pestaña no puede desaparecer desde su propio botón.
    m_barra->onCloseRequested = [this](int i) {
        luego([this, id = m_pestanas[size_t(i)].id] {
            if (alCerrar)
                alCerrar(id);
        });
    };
    m_barra->onMoveRequested = [this](int de, int a) {
        const int id = actual();
        const Pestana p = m_pestanas[size_t(de)];
        m_pestanas.erase(m_pestanas.begin() + de);
        m_pestanas.insert(m_pestanas.begin() + a, p);
        m_barra->moveTab(de, a);
        elegir(id);
    };
    // Las pestañas no se sacan a otra ventana.
    m_barra->onDetachRequested = [this](int, ui::PointF) { m_barra->cancelDetach(); };
    m_comandos = m_arriba->addChild<BotonIcono>("tx-comando", "Comandos guardados (Ctrl+Mayús+P)");
    m_comandos->setName("terminal:comandos");
    m_comandos->alPulsar = [this] { abrirComandos(); };
    m_contenido = addChild<Pila>();
    m_contenido->setLayoutHints(todo());
    m_vacio = addChild<Vacio>("tx-terminal", "Ninguna sesión abierta", "Elige un servidor para conectarte.",
                              "Ver servidores");
    m_vacio->alPulsar = [this] {
        if (alVerServidores)
            alVerServidores();
    };
    mostrar(-1);
}

void PaginaTerminales::abrirComandos()
{
    if (m_pestanas.empty())
        return;
    m_menuComandos.clear();
    const std::vector<ComandoDto> comandos = alPedirComandos ? alPedirComandos() : std::vector<ComandoDto>();
    for (const ComandoDto& c : comandos) {
        const size_t i = m_menuComandos.addItem(c.nombre, [this, c] {
            if (alComando)
                alComando(c);
        });
        m_menuComandos.setItemMaximumWidth(i, 320);
    }
    if (!comandos.empty())
        m_menuComandos.addSeparator();
    m_menuComandos.addItem(comandos.empty() ? "Guardar un comando…" : "Administrar comandos…", [this] {
        if (alVerComandos)
            alVerComandos();
    });
    m_menuComandos.popupFor(m_comandos);
}

VistaSesion& PaginaTerminales::anadir(int id, const std::string& titulo)
{
    auto* v = m_contenido->addChild<VistaSesion>(titulo);
    m_pestanas.push_back({id, v});
    m_barra->insertTab(int(m_pestanas.size()) - 1, titulo);
    elegir(id);
    return *v;
}

void PaginaTerminales::quitar(int id)
{
    const auto it = std::ranges::find(m_pestanas, id, &Pestana::id);
    if (it == m_pestanas.end())
        return;
    const int i = int(it - m_pestanas.begin());
    const int antes = actual();
    m_contenido->takeChild(it->vista);
    m_pestanas.erase(it);
    m_barra->removeTab(i);
    if (antes != id)
        elegir(antes);
    else
        mostrar(std::min(i, int(m_pestanas.size()) - 1));
}

void PaginaTerminales::elegir(int id)
{
    const auto it = std::ranges::find(m_pestanas, id, &Pestana::id);
    if (it != m_pestanas.end())
        mostrar(int(it - m_pestanas.begin()));
}

int PaginaTerminales::actual() const
{
    const int i = m_barra->currentIndex();
    return i >= 0 && i < int(m_pestanas.size()) ? m_pestanas[size_t(i)].id : 0;
}

void PaginaTerminales::siguiente(int paso)
{
    const int n = int(m_pestanas.size());
    if (n > 1)
        mostrar((m_barra->currentIndex() + paso + n) % n);
}

void PaginaTerminales::mostrar(int indice)
{
    const bool hay = !m_pestanas.empty();
    m_arriba->setVisible(hay);
    m_contenido->setVisible(hay);
    m_vacio->setVisible(!hay);
    if (!hay || indice < 0)
        return;
    m_barra->setCurrentIndex(indice);
    for (size_t i = 0; i < m_pestanas.size(); ++i)
        m_pestanas[i].vista->setVisible(int(i) == indice);
    m_pestanas[size_t(indice)].vista->terminal().setFocus();
}
