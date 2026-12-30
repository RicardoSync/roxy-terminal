#include "view/acerca.h"

#include "version.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

namespace {

void dato(ui::View* padre, const std::string& que, const std::string& valor)
{
    if (valor.empty())
        return;
    auto* fila = padre->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setSpacing(10);
    rotulo(fila, que, 400, ColorId::DisabledText);
    // Solo su ancho: así queda pegado a la derecha.
    rotulo(fila, valor, 500)->setLayoutHints({});
}

} // namespace

std::unique_ptr<ui::DialogWindow> crearAcerca(ui::Window* ventana, std::function<void(const std::string&)> alAbrirWeb)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, "Acerca de", 380);
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(10);

    logotipo(c, 104);
    const auto centrado = [c](const std::string& t, int peso, ColorId color) {
        ui::Label* l = rotulo(c, t, peso, color);
        l->setTextAlignment(ui::Label::TextAlignment::Center);
        l->setWrap(true);
        return l;
    };
    centrado(version::kNombre, 700, ColorId::Text)->setFontSize(20);
    centrado(version::kDescripcion, 400, ColorId::DisabledText);
    hueco(c, 6);

    c->setName("acerca");
    dato(c, "Versión", version::kNumero);
    dato(c, "Desarrollador", version::kDesarrollador);
    dato(c, "Licencia", version::kLicencia);
    for (const version::Biblioteca& b : version::bibliotecas())
        dato(c, b.nombre, b.version);

    if (const std::string web = version::kWeb; !web.empty()) {
        auto* b = c->addChild<ui::DialogButton>("Página del proyecto");
        b->setLayoutHints(ancho());
        b->onClicked = [alAbrirWeb = std::move(alAbrirWeb), web] {
            if (alAbrirWeb)
                alAbrirWeb(web);
        };
    }
    return dialogo;
}
