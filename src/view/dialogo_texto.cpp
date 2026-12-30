#include "view/dialogo_texto.h"

#include "util/texto.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;

std::unique_ptr<ui::DialogWindow> crearDialogoTexto(ui::Window* ventana, const std::string& titulo,
                                                    const std::string& etiqueta, const std::string& inicial,
                                                    const std::string& boton,
                                                    std::function<std::string(const std::string&)> alAceptar, bool secreto)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, titulo, 360);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(12);
    auto* f = campo(c, etiqueta, "texto");
    f->setText(inicial);
    f->selectAll();
    if (secreto) {
        f->setEchoMode(ui::TextField::EchoMode::Password);
        f->setInputPurpose(ui::TextPurpose::Password);
    }
    auto* error = rotuloError(c);
    const Pie botones = pie(c, boton);
    const auto aceptar = [=, alAceptar = std::move(alAceptar)] {
        const std::string e = alAceptar(secreto ? f->text() : texto::recortar(f->text()));
        ponerError(error, e);
        if (e.empty())
            d->close();
    };
    f->onAccepted = aceptar;
    botones.aceptar->onClicked = aceptar;
    botones.cancelar->onClicked = [d] { d->close(); };
    f->setFocus();
    return dialogo;
}
