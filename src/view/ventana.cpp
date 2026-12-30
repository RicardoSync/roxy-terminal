#include "view/ventana.h"

#include "ui/keys.h"
#include "ui/window_header.h"
#include "util/texto.h"
#include "version.h"
#include "view/dialogo_texto.h"
#include "view/glifos.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

// Una fila de la barra lateral, con un contador opcional.
class Ventana::Entrada : public ui::Row
{
public:
    Entrada(const std::string& id, const std::string& titulo, const std::string& glifo, ui::Color color)
    {
        setName("seccion:" + id);
        setLayoutHints(ancho());
        setMargins({8, 6, 10, 6});
        setSpacing(10);
        addChild<Insignia>(glifo, color, 24);
        m_texto = rotulo(this, titulo, 500);
        m_contador = addChild<ui::Label>();
        m_contador->setWeight(600);
        m_contador->setVisible(false);
    }
    std::function<void()> alPulsar;
    void setElegida(bool elegida)
    {
        m_elegida = elegida;
        m_texto->setColor(elegida ? ColorId::HighlightedText : ColorId::Text);
        m_contador->setColor(elegida ? ColorId::HighlightedText : ColorId::DisabledText);
        requestPaint();
    }
    void setContador(int n)
    {
        m_contador->setText(std::to_string(n));
        m_contador->setVisible(n > 0);
    }
    bool acceptsPointer() const override { return true; }

protected:
    void paint(ui::Painter& painter) override
    {
        const ui::Theme& tema = ui::Theme::current();
        if (m_elegida)
            painter.fillRoundedRect(localRect(), tema.mediumRadius, tema.highlight, ui::themeCorners());
        else if (m_encima)
            painter.fillRoundedRect(localRect(), tema.mediumRadius, tema.text.withAlpha(0.06), ui::themeCorners());
    }
    void pointerEnter() override { m_encima = true; requestPaint(); }
    void pointerLeave() override { m_encima = false; requestPaint(); }
    void pointerPress(const ui::PointerEvent& event) override
    {
        if (event.button == ui::MouseButton::Left && alPulsar)
            alPulsar();
    }

private:
    ui::Label* m_texto;
    ui::Label* m_contador;
    bool m_elegida = false;
    bool m_encima = false;
};

namespace {

// Los diálogos del toolkit no lo traen.
void cerrarConEscape(ui::DialogWindow& d)
{
    d.window()->addShortcut(0, ui::key::Escape, [&d] { d.close(); });
}

} // namespace

Ventana::Ventana()
    : m_aviso(&m_window)
{
    registrarGlifos();
    m_window.setTitle(version::kNombre);
    m_window.setMinimumSize({820, 520});
    m_window.resize({1060, 700});

    auto raiz = std::make_unique<ui::Column>();
    auto* arriba = raiz->addChild<ui::WindowHeader>();
    arriba->setLayoutHints(ancho());
    arriba->setContentUnderButtons(true);
    auto* titulo = arriba->setContent<ui::Label>(version::kNombre);
    titulo->setWeight(600);
    titulo->setTextAlignment(ui::Label::TextAlignment::Center);
    titulo->setVerticallyCentered(true);

    auto* cuerpo = raiz->addChild<ui::Row>();
    cuerpo->setLayoutHints(todo());
    auto* lateral = cuerpo->addChild<ui::Column>();
    ui::LayoutHints fijo = anchoFijo(200);
    fijo.fillHeight = true;
    lateral->setLayoutHints(fijo);
    lateral->setMargins({12, 4, 4, 16});
    lateral->setSpacing(4);
    const auto entrada = [&](const char* id, const char* nombre, const char* glifo, ui::Color color) {
        auto* e = lateral->addChild<Entrada>(id, nombre, glifo, color);
        e->alPulsar = [this, clave = std::string(id)] { abrirSeccion(clave); };
        m_entradas[id] = e;
    };
    entrada("servidores", "Servidores", "tx-servidor", ui::accent::blue);
    entrada("terminales", "Terminales", "tx-terminal", ui::accent::grey);
    entrada("archivos", "Archivos", "tx-carpeta", ui::accent::purple);
    entrada("comandos", "Comandos", "tx-comando", ui::accent::pink);
    entrada("llaves", "Llaves", "tx-llave", ui::accent::orange);
    entrada("huellas", "Conocidos", "tx-huella", ui::accent::green);
    lateral->addStretch();
    entrada("ajustes", "Ajustes", "tx-ajustes", ui::accent::grey);
    auto* pieLateral = lateral->addChild<ui::Column>();
    pieLateral->setLayoutHints(ancho());
    pieLateral->setMargins({8, 8, 4, 0});
    m_nota = rotulo(pieLateral, {}, 400, ColorId::DisabledText);
    m_nota->setFontSize(11);
    m_nota->setWrap(true);

    auto* contenido = cuerpo->addChild<ui::Column>();
    contenido->setLayoutHints(todo());
    m_paginas["servidores"] = m_servidores = contenido->addChild<PaginaServidores>();
    m_paginas["terminales"] = m_terminales = contenido->addChild<PaginaTerminales>();
    m_paginas["archivos"] = m_archivos = contenido->addChild<PaginaArchivos>();
    m_paginas["comandos"] = m_comandos = contenido->addChild<PaginaComandos>();
    m_paginas["llaves"] = m_llaves = contenido->addChild<PaginaLlaves>();
    m_paginas["huellas"] = m_huellas = contenido->addChild<PaginaHuellas>();
    m_paginas["ajustes"] = m_ajustes = contenido->addChild<PaginaAjustes>();
    for (auto& [id, pagina] : m_paginas)
        pagina->setLayoutHints(todo());

    m_window.setContentView(std::move(raiz));
    abrirSeccion("servidores");
}

void Ventana::abrirSeccion(const std::string& id)
{
    if (!m_paginas.contains(id))
        return;
    m_seccion = id;
    for (auto& [clave, pagina] : m_paginas)
        pagina->setVisible(clave == id);
    for (auto& [clave, entrada] : m_entradas)
        entrada->setElegida(clave == id);
    if (id == "terminales")
        m_terminales->elegir(m_terminales->actual());
}

void Ventana::setSesiones(int abiertas) { m_entradas["terminales"]->setContador(abiertas); }

bool Ventana::intentar(const std::function<void()>& que)
{
    try {
        que();
        return true;
    } catch (const std::exception& e) {
        avisar(e.what());
        return false;
    }
}

void Ventana::preguntar(const std::string& titulo, const std::string& texto, const std::string& boton,
                        std::function<void()> alAceptar, bool destructivo, std::function<void()> alRechazar)
{
    encolar({titulo, texto, boton, std::move(alAceptar), std::move(alRechazar), {}, destructivo});
}

void Ventana::pedirSecreto(const std::string& titulo, const std::string& etiqueta, const std::string& boton,
                           std::function<void(std::optional<std::string>)> alResponder)
{
    encolar({titulo, etiqueta, boton, {}, {}, std::move(alResponder), false});
}

void Ventana::encolar(Pregunta pregunta)
{
    m_preguntas.push_back(std::move(pregunta));
    if (m_preguntas.size() == 1)
        siguientePregunta();
}

void Ventana::siguientePregunta()
{
    const Pregunta& p = m_preguntas.front();
    m_pregunta.reset();
    m_secreto.reset();
    // Después: la respuesta puede abrir otra pregunta, que destruye esta.
    const auto acabar = [this](std::function<void()> respuesta) {
        luego([this, respuesta = std::move(respuesta)] {
            m_preguntas.pop_front();
            if (respuesta)
                respuesta();
            if (!m_preguntas.empty())
                siguientePregunta();
        });
    };
    if (p.alResponder) {
        auto respuesta = std::make_shared<std::optional<std::string>>();
        m_secreto = crearDialogoTexto(&m_window, p.titulo, p.texto, {}, p.boton, [respuesta](const std::string& t) {
            *respuesta = t;
            return std::string();
        }, true);
        m_secreto->onClosed = [acabar, respuesta, f = p.alResponder] { acabar([respuesta, f] { f(*respuesta); }); };
        m_secreto->show();
        cerrarConEscape(*m_secreto);
        return;
    }
    m_pregunta = std::make_unique<ui::ConfirmDialog>(&m_window, p.titulo, p.texto);
    m_pregunta->setConfirmText(p.boton);
    m_pregunta->setCancelText("Cancelar");
    m_pregunta->setDestructive(p.destructivo);
    m_pregunta->onAccepted = [acabar, f = p.alAceptar] { acabar(f); };
    m_pregunta->onRejected = [acabar, f = p.alRechazar] { acabar(f); };
    m_pregunta->show();
}

void Ventana::mostrarDialogo(std::unique_ptr<ui::DialogWindow> dialogo)
{
    m_dialogo = std::move(dialogo);
    m_dialogo->show();
    cerrarConEscape(*m_dialogo);
}
