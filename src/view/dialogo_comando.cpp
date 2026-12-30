#include "view/dialogo_comando.h"

#include "ui/combo_box.h"
#include "ui/switch.h"
#include "ui/text_area.h"
#include "util/texto.h"
#include "view/componentes.h"
#include "view/vista_terminal.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow> crearDialogoComando(ui::Window* ventana, const ComandoDto& comando,
                                                      const std::vector<ServidorDto>& servidores,
                                                      std::function<std::string(const ComandoDto&)> alGuardar)
{
    const bool nuevo = comando.id == 0;
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, nuevo ? "Nuevo comando" : "Editar comando", 460);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(12);
    auto* nombre = campo(c, "Nombre", "nombre", "Opcional: por ejemplo, Espacio en disco");
    const auto titulado = [c](const char* titulo) {
        auto* grupo = c->addChild<ui::Column>();
        grupo->setLayoutHints(ancho());
        grupo->setSpacing(4);
        rotulo(grupo, titulo, 500, ColorId::DisabledText)->setFontSize(11);
        return grupo;
    };
    auto* orden = titulado("Comando")->addChild<ui::TextArea>();
    orden->setName("orden");
    orden->setPlaceholder("df -h");
    orden->setWrapMode(ui::TextArea::WrapMode::WrapAnywhere);
    orden->setFont(VistaTerminal::fuente({}), 0, 400);
    ui::LayoutHints alto = ancho();
    alto.preferredHeight = 96;
    orden->setLayoutHints(alto);

    std::vector<std::string> nombres {"Todos los servidores"};
    int actual = 0;
    for (const ServidorDto& s : servidores) {
        if (s.id == comando.servidorId)
            actual = int(nombres.size());
        nombres.push_back("Solo " + s.nombre());
    }
    auto* servidor = titulado("Disponible en")->addChild<ui::ComboBox>(nombres);
    servidor->setName("servidor");
    servidor->setLayoutHints(ancho());
    servidor->setCurrentIndex(actual);
    auto* ejecutar = c->addChild<ui::Switch>("Ejecutar al elegirlo");
    ejecutar->setName("ejecutar");
    ejecutar->setChecked(comando.ejecutar);
    auto* nota = rotulo(c, "Apagado, solo se escribe en la terminal, para revisarlo antes de pulsar Intro.", 400, ColorId::DisabledText);
    nota->setFontSize(11);
    nota->setWrap(true);
    auto* error = rotuloError(c);
    const Pie botones = pie(c, nuevo ? "Crear" : "Guardar");
    nombre->setText(comando.nombre);
    orden->setText(comando.orden);

    const auto guardar = [=, base = comando, alGuardar = std::move(alGuardar)] {
        ComandoDto n = base;
        n.nombre = texto::recortar(nombre->text());
        n.orden = texto::recortar(orden->text());
        const int i = servidor->currentIndex();
        n.servidorId = i > 0 ? servidores[size_t(i) - 1].id : 0;
        n.ejecutar = ejecutar->isChecked();
        const std::string e = alGuardar(n);
        ponerError(error, e);
        if (e.empty())
            d->close();
    };
    nombre->onAccepted = guardar;
    botones.aceptar->onClicked = guardar;
    botones.cancelar->onClicked = [d] { d->close(); };
    orden->setFocus();
    return dialogo;
}
