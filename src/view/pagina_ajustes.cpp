#include "view/pagina_ajustes.h"

#include <algorithm>
#include <cmath>

#include "ui/glyph_run.h"
#include "util/texto.h"
#include "version.h"
#include "view/esquemas.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {

// Título y explicación a la izquierda; el control va a la derecha.
ui::Row* opcion(ui::View* padre, const std::string& titulo, const std::string& detalle = {})
{
    auto* fila = padre->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setSpacing(16);
    auto* textos = fila->addChild<ui::Column>();
    textos->setLayoutHints(ancho());
    textos->setSpacing(2);
    rotulo(textos, titulo, 500);
    if (!detalle.empty())
        rotulo(textos, detalle, 400, ColorId::DisabledText)->setWrap(true);
    return fila;
}

ui::Column* grupo(ui::View* padre, const std::string& titulo)
{
    rotulo(padre, titulo, 600, ColorId::DisabledText);
    auto* t = padre->addChild<Tarjeta>();
    t->setMargins({16, 14, 16, 14});
    auto* c = t->addChild<ui::Column>();
    c->setLayoutHints(ancho());
    c->setSpacing(14);
    return c;
}

PantallaDto muestra()
{
    PantallaDto p;
    p.columnas = 44;
    p.filas = 3;
    p.celdas.assign(size_t(p.columnas) * p.filas, {});
    const auto escribir = [&](int x, int y, const std::string& s, ColorCelda color, bool negrita = false) {
        for (char32_t c : texto::aUtf32(s))
            p.en(x++, y) = {c, color, kColorNormal, negrita};
    };
    escribir(0, 0, "ana@servidor", 2, true);
    escribir(12, 0, ":", kColorNormal);
    escribir(13, 0, "~", 4, true);
    escribir(14, 0, "$ ls", kColorNormal);
    escribir(0, 1, "respaldos", 4, true);
    escribir(11, 1, "desplegar.sh", 2);
    escribir(25, 1, "notas.txt", kColorNormal);
    escribir(0, 2, "aviso:", 3);
    escribir(7, 2, "quedan 12 GB", kColorNormal);
    p.cursorX = 20;
    p.cursorY = 2;
    return p;
}

} // namespace

PaginaAjustes::PaginaAjustes()
{
    cabecera(this, "Ajustes");
    auto* c = desplazable(this);

    auto* terminal = grupo(c, "Terminal");
    m_fuentes = {""};
    std::vector<std::string> nombres = {"La del sistema"};
    for (const ui::FontFamily& f : ui::fontFamilies()) {
        if (f.fixedPitch) {
            m_fuentes.push_back(f.name);
            nombres.push_back(f.name);
        }
    }
    m_fuente = opcion(terminal, "Fuente")->addChild<ui::ComboBox>(nombres);
    m_fuente->setName("ajustes:fuente");
    m_fuente->setLayoutHints(anchoFijo(220));
    m_fuente->onActivated = [this](int i) {
        m_preferencias.fuente = m_fuentes[size_t(i)];
        cambiar();
    };
    auto* tamano = opcion(terminal, "Tamaño");
    m_tamano = tamano->addChild<ui::Slider>();
    m_tamano->setName("ajustes:tamano");
    m_tamano->setRange(8, 24);
    m_tamano->setStepSize(1);
    m_tamano->setSnapMode(ui::Slider::SnapMode::SnapAlways);
    m_tamano->setLayoutHints(anchoFijo(170));
    m_tamano->onMoved = [this](double v) {
        m_preferencias.tamanoFuente = std::round(v);
        cambiar();
    };
    m_cuanto = rotulo(tamano, {});
    m_cuanto->setLayoutHints(anchoFijo(34));
    m_cuanto->setTextAlignment(ui::Label::TextAlignment::Right);
    std::vector<std::string> temas;
    for (const Esquema& e : esquemas())
        temas.push_back(e.nombre);
    m_esquema = opcion(terminal, "Colores")->addChild<ui::ComboBox>(temas);
    m_esquema->setName("ajustes:colores");
    m_esquema->setLayoutHints(anchoFijo(220));
    m_esquema->onActivated = [this](int i) {
        m_preferencias.esquema = i;
        cambiar();
    };
    m_muestra = terminal->addChild<VistaTerminal>();
    m_muestra->setEnabled(false);
    m_muestra->setPantalla(muestra());
    m_confirmar = opcion(terminal, "Confirmar antes de cerrar", "Pregunta al cerrar una sesión que sigue conectada.")
                      ->addChild<ui::Switch>();
    m_confirmar->setName("ajustes:confirmar");
    m_confirmar->onToggled = [this](bool si) {
        m_preferencias.confirmarCierre = si;
        cambiar();
    };

    auto* seguridad = grupo(c, "Seguridad");
    opcion(seguridad, "Datos cifrados",
           "Servidores, contraseñas y llaves se guardan cifrados con AES-256. La clave está en el llavero del sistema, "
           "que se abre al iniciar tu sesión.");
    auto* copia = opcion(seguridad, "Copia de seguridad",
                         "Un archivo cifrado con la contraseña que elijas. Importar añade lo que falte, sin cambiar lo que ya tienes.");
    copia->setSpacing(8);
    m_importar = copia->addChild<ui::DialogButton>("Importar…");
    m_importar->setName("ajustes:importar");
    m_importar->onClicked = [this] {
        if (alImportar)
            alImportar();
    };
    m_exportar = copia->addChild<ui::DialogButton>("Exportar…");
    m_exportar->setName("ajustes:exportar");
    m_exportar->onClicked = [this] {
        if (alExportar)
            alExportar();
    };

    auto* informacion = grupo(c, "Información");
    auto* acerca = opcion(informacion, version::kNombre, std::string("Versión ") + version::kNumero)
                       ->addChild<ui::DialogButton>("Acerca de…");
    acerca->setName("ajustes:acerca");
    acerca->onClicked = [this] {
        if (alAcerca)
            alAcerca();
    };
    mostrar();
}

void PaginaAjustes::setPreferencias(const PreferenciasDto& preferencias)
{
    m_preferencias = preferencias;
    mostrar();
}

void PaginaAjustes::setCopiaDisponible(bool si)
{
    m_exportar->setEnabled(si);
    m_importar->setEnabled(si);
}

void PaginaAjustes::cambiar()
{
    mostrar();
    if (alCambiar)
        alCambiar(m_preferencias);
}

void PaginaAjustes::mostrar()
{
    const auto it = std::ranges::find(m_fuentes, m_preferencias.fuente);
    m_fuente->setCurrentIndex(it == m_fuentes.end() ? 0 : int(it - m_fuentes.begin()));
    m_tamano->setValue(m_preferencias.tamanoFuente);
    m_cuanto->setText(std::to_string(int(m_preferencias.tamanoFuente)) + " pt");
    m_esquema->setCurrentIndex(m_preferencias.esquema);
    m_confirmar->setChecked(m_preferencias.confirmarCierre);
    m_muestra->setPreferencias(m_preferencias);
    // Tres líneas de texto, sea cual sea la fuente.
    const ui::FontMetrics medidas({VistaTerminal::fuente(m_preferencias), m_preferencias.tamanoFuente});
    ui::LayoutHints h = ancho();
    h.preferredHeight = std::ceil(medidas.lineSpacingF() * 3) + 24;
    m_muestra->setLayoutHints(h);
}
