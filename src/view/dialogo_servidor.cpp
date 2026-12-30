#include "view/dialogo_servidor.h"

#include "service/validacion.h"
#include "ui/combo_box.h"
#include "ui/segmented_control.h"
#include "ui/switch.h"
#include "util/texto.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow> crearDialogoServidor(ui::Window* ventana, const ServidorDto& s,
                                                       const std::vector<LlaveDto>& llaves,
                                                       AlGuardarServidor alGuardar)
{
    const bool nuevo = s.id == 0;
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, nuevo ? "Nuevo servidor" : "Editar servidor", 420);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(12);

    auto* etiqueta = campo(c, "Nombre", "etiqueta", "Opcional: por ejemplo, Web producción");
    auto* fila = c->addChild<ui::Row>();
    fila->setLayoutHints(ancho());
    fila->setSpacing(10);
    auto* host = campo(fila, "IP o dominio", "host", "ejemplo.com");
    auto* puerto = campo(fila, "Puerto", "puerto", "22");
    puerto->parent()->setLayoutHints(anchoFijo(84));
    puerto->setInputPurpose(ui::TextPurpose::Digits);
    puerto->setMaximumLength(5);
    auto* usuario = campo(c, "Usuario", "usuario", "root");

    auto* modo = c->addChild<ui::SegmentedControl>(std::vector<std::string> {"Contraseña", "Llave SSH"});
    modo->setName("modo");
    modo->setLayoutHints(ancho());

    auto* conClave = c->addChild<ui::Column>();
    conClave->setLayoutHints(ancho());
    conClave->setSpacing(8);
    const bool habia = !nuevo && s.autenticacion == Autenticacion::Contrasena;
    auto* clave = campo(conClave, "Contraseña", "contrasena", habia ? "Guardada: déjala vacía para no cambiarla" : "Vacía: se pedirá al conectar");
    clave->setEchoMode(ui::TextField::EchoMode::Password);
    clave->setInputPurpose(ui::TextPurpose::Password);
    auto* ver = conClave->addChild<ui::Switch>("Mostrar contraseña");
    ver->onToggled = [clave](bool si) {
        clave->setEchoMode(si ? ui::TextField::EchoMode::Normal : ui::TextField::EchoMode::Password);
    };

    auto* conLlave = c->addChild<ui::Column>();
    conLlave->setLayoutHints(ancho());
    conLlave->setSpacing(4);
    rotulo(conLlave, "Llave", 500, ColorId::DisabledText)->setFontSize(11);
    std::vector<std::string> nombres;
    // Si la suya ya no existe, que se elija otra a propósito.
    int actual = llaves.empty() || s.llaveId != 0 ? -1 : 0;
    for (size_t i = 0; i < llaves.size(); ++i) {
        nombres.push_back(llaves[i].nombre + " (" + nombreTipo(llaves[i].tipo) + ")");
        if (llaves[i].id == s.llaveId)
            actual = int(i);
    }
    auto* llave = conLlave->addChild<ui::ComboBox>(nombres);
    llave->setName("llave");
    llave->setLayoutHints(ancho());
    llave->setCurrentIndex(actual);
    llave->setEnabled(!llaves.empty());
    if (llaves.empty())
        rotulo(conLlave, "Aún no tienes llaves. Crea una en la sección Llaves.", 400, ColorId::DisabledText)->setWrap(true);

    auto* error = rotuloError(c);
    const Pie botones = pie(c, nuevo ? "Crear" : "Guardar");

    etiqueta->setText(s.etiqueta);
    host->setText(s.host);
    puerto->setText(std::to_string(s.puerto));
    usuario->setText(s.usuario);
    const auto elegir = [conClave, conLlave](int i) {
        conClave->setVisible(i == 0);
        conLlave->setVisible(i == 1);
    };
    modo->onCurrentChanged = elegir;
    modo->setCurrentIndex(s.autenticacion == Autenticacion::Llave ? 1 : 0);
    elegir(modo->currentIndex());

    const auto guardar = [=, alGuardar = std::move(alGuardar), base = s] {
        ServidorDto n = base;
        n.etiqueta = texto::recortar(etiqueta->text());
        n.host = texto::recortar(host->text());
        const std::string p = texto::recortar(puerto->text());
        n.puerto = p.empty() ? 22 : validacion::puerto(p);
        n.usuario = texto::recortar(usuario->text());
        n.autenticacion = modo->currentIndex() == 1 ? Autenticacion::Llave : Autenticacion::Contrasena;
        const int i = llave->currentIndex();
        n.llaveId = n.autenticacion == Autenticacion::Llave && i >= 0 ? llaves[size_t(i)].id : 0;
        const std::string e = alGuardar(n, clave->text().empty() ? std::nullopt : std::optional(clave->text()));
        ponerError(error, e);
        if (e.empty())
            d->close();
    };
    for (ui::TextField* f : {etiqueta, host, puerto, usuario, clave})
        f->onAccepted = guardar;
    botones.aceptar->onClicked = guardar;
    botones.cancelar->onClicked = [d] { d->close(); };
    (nuevo ? host : etiqueta)->setFocus();
    return dialogo;
}
