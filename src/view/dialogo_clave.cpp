#include "view/dialogo_clave.h"

#include "util/texto.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow> crearDialogoClave(ui::Window* ventana, const std::string& titulo,
                                                    const std::string& texto, const std::string& boton,
                                                    std::function<std::string(const std::string&)> alAceptar)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, titulo, 400);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(12);
    rotulo(c, texto, 400, ColorId::DisabledText)->setWrap(true);
    auto* clave = campo(c, "Contraseña", "clave");
    auto* repetir = campo(c, "Repite la contraseña", "repetir");
    for (ui::TextField* f : {clave, repetir}) {
        f->setEchoMode(ui::TextField::EchoMode::Password);
        f->setInputPurpose(ui::TextPurpose::Password);
    }
    auto* error = rotuloError(c);
    const Pie botones = pie(c, boton);
    const auto aceptar = [=, alAceptar = std::move(alAceptar)] {
        std::string e;
        if (texto::aUtf32(clave->text()).size() < 8)
            e = "Usa al menos 8 caracteres.";
        else if (clave->text() != repetir->text())
            e = "Las contraseñas no coinciden.";
        else
            e = alAceptar(clave->text());
        ponerError(error, e);
        if (e.empty())
            d->close();
    };
    clave->onAccepted = aceptar;
    repetir->onAccepted = aceptar;
    botones.aceptar->onClicked = aceptar;
    botones.cancelar->onClicked = [d] { d->close(); };
    clave->setFocus();
    return dialogo;
}
