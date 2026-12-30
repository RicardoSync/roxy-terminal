#include "view/dialogo_llave.h"

#include "ui/segmented_control.h"
#include "util/texto.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow>
crearDialogoLlave(ui::Window* ventana,
                  std::function<std::string(const std::string&, TipoLlave, const std::string&)> alGenerar)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, "Generar llave", 400);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(12);
    auto* nombre = campo(c, "Nombre", "nombre", "Por ejemplo, Portátil");
    auto* tipo = c->addChild<ui::SegmentedControl>(std::vector<std::string> {"Ed25519", "RSA 4096"});
    tipo->setName("tipo");
    tipo->setLayoutHints(ancho());
    rotulo(c, "Ed25519 es la recomendada. Usa RSA solo con servidores antiguos.", 400, ColorId::DisabledText)->setWrap(true);
    auto* frase = campo(c, "Frase de paso", "frase", "Opcional");
    auto* repetir = campo(c, "Repite la frase", "repetir");
    for (ui::TextField* f : {frase, repetir}) {
        f->setEchoMode(ui::TextField::EchoMode::Password);
        f->setInputPurpose(ui::TextPurpose::Password);
    }
    auto* error = rotuloError(c);
    const Pie botones = pie(c, "Generar");
    const auto generar = [=, alGenerar = std::move(alGenerar)] {
        const std::string n = texto::recortar(nombre->text());
        std::string e;
        if (n.empty())
            e = "Escribe un nombre.";
        else if (frase->text() != repetir->text())
            e = "Las frases no coinciden.";
        else
            e = alGenerar(n, tipo->currentIndex() == 1 ? TipoLlave::Rsa4096 : TipoLlave::Ed25519, frase->text());
        ponerError(error, e);
        if (e.empty())
            d->close();
    };
    for (ui::TextField* f : {nombre, frase, repetir})
        f->onAccepted = generar;
    botones.aceptar->onClicked = generar;
    botones.cancelar->onClicked = [d] { d->close(); };
    nombre->setFocus();
    return dialogo;
}
