#include "view/bienvenida.h"

#include "version.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

Bienvenida::Bienvenida()
{
    setName("bienvenida");
    setLayoutHints(todo());
    setMargins({24, 8, 24, 16});
    setSpacing(8);
    ui::LayoutHints centro;
    centro.alignment = ui::Alignment::Center;

    addStretch();
    logotipo(this, 112);
    const auto centrado = [&](const std::string& t, int peso, ColorId color) {
        ui::Label* l = rotulo(this, t, peso, color);
        l->setTextAlignment(ui::Label::TextAlignment::Center);
        l->setWrap(true);
        return l;
    };
    centrado(version::kNombre, 700, ColorId::Text)->setFontSize(26);
    centro.preferredWidth = 440;
    centrado(version::kDescripcion, 400, ColorId::DisabledText)->setLayoutHints(centro);
    hueco(this, 10);

    auto* partes = addChild<ui::Column>();
    partes->setLayoutHints(centro);
    partes->setSpacing(10);
    const auto parte = [partes](const char* glifo, ui::Color color, const char* titulo, const char* texto) {
        auto* fila = partes->addChild<ui::Row>();
        fila->setLayoutHints(ancho());
        fila->setSpacing(12);
        fila->addChild<Insignia>(glifo, color, 34);
        auto* textos = fila->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, titulo, 600);
        rotulo(textos, texto, 400, ColorId::DisabledText)->setWrap(true);
    };
    parte("tx-terminal", ui::accent::blue, "Terminal", "Sesiones SSH en pestañas y tus comandos guardados, a un clic.");
    parte("tx-carpeta", ui::accent::purple, "Archivos", "Copia, edita y ordena los archivos del servidor por SFTP.");
    parte("tx-llave", ui::accent::orange, "Llaves", "Crea llaves e instálalas para entrar sin contraseña.");
    hueco(this, 12);

    auto* boton = addChild<ui::DialogButton>("Añadir el primer servidor", true);
    boton->setName("bienvenida:empezar");
    centro.preferredWidth = 240;
    boton->setLayoutHints(centro);
    boton->onClicked = [this] {
        if (alEmpezar)
            alEmpezar();
    };
    addStretch();
}
