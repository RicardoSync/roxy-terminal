#include "view/dialogo_repetidos.h"

#include <algorithm>

#include "ui/check_box.h"
#include "ui/scroll_view.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow> crearDialogoRepetidos(ui::Window* ventana, const std::vector<RepetidoDto>& repetidos,
                                                        size_t otros,
                                                        std::function<void(const std::vector<bool>&)> alAceptar)
{
    const size_t n = repetidos.size();
    auto dialogo = std::make_unique<ui::DialogWindow>(
        ventana, n == 1 ? "Ya existe en el destino" : "Ya existen " + std::to_string(n) + " en el destino", 460);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(10);
    std::string texto = "Marca lo que quieras reemplazar; lo demás se omite.";
    if (std::ranges::any_of(repetidos, &RepetidoDto::carpeta))
        texto += " En las carpetas se añade lo que falte y se reemplazan los archivos que coincidan.";
    if (otros > 0)
        texto += otros == 1 ? " El otro elemento se copiará igualmente." : " Los otros " + std::to_string(otros) + " se copiarán igualmente.";
    rotulo(c, texto, 400, ColorId::DisabledText)->setWrap(true);

    ui::CheckBox* todos = nullptr;
    if (n > 1) {
        todos = c->addChild<ui::CheckBox>("Reemplazar todos");
        todos->setName("repetidos:todos");
    }
    auto* vista = c->addChild<ui::ScrollView>();
    ui::LayoutHints alto = ancho();
    alto.preferredHeight = std::min(double(n), 6.0) * 46;
    vista->setLayoutHints(alto);
    auto* lista = vista->setContent<ui::Column>();
    lista->setMargins({0, 0, 10, 0});
    std::vector<ui::CheckBox*> casillas;
    for (size_t i = 0; i < n; ++i) {
        auto* fila = lista->addChild<ui::Row>();
        ui::LayoutHints h = ancho();
        h.preferredHeight = 46;
        fila->setLayoutHints(h);
        fila->setSpacing(8);
        auto* casilla = fila->addChild<ui::CheckBox>();
        casilla->setName("repetido:" + std::to_string(i));
        casillas.push_back(casilla);
        fila->addChild<ui::Icon>(repetidos[i].carpeta ? "tx-carpeta" : "tx-archivo", 16)
            ->setColor(repetidos[i].carpeta ? ui::accent::blue : ui::accent::grey);
        auto* textos = fila->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, repetidos[i].nombre, 500)->setElide(ui::Label::Elide::Middle);
        auto* detalle = rotulo(textos, repetidos[i].detalle, 400, ColorId::DisabledText);
        detalle->setFontSize(11);
        detalle->setElide(ui::Label::Elide::Right);
    }

    const Pie botones = pie(c, "");
    const auto contar = [=] {
        const size_t si = size_t(std::ranges::count_if(casillas, &ui::CheckBox::isChecked));
        if (todos)
            todos->setChecked(si == n);
        const std::string cuantos = std::to_string(si), resto = std::to_string(n - si);
        botones.aceptar->setText(n == 1      ? (si ? "Reemplazar" : "Omitir")
                                 : si == 0   ? "Omitir los " + resto
                                 : si == n   ? "Reemplazar los " + cuantos
                                             : "Reemplazar " + cuantos + ", omitir " + resto);
        botones.aceptar->setDestructive(si > 0);
    };
    for (ui::CheckBox* casilla : casillas)
        casilla->onToggled = [contar](bool) { contar(); };
    if (todos)
        todos->onToggled = [casillas, contar](bool si) {
            for (ui::CheckBox* casilla : casillas)
                casilla->setChecked(si);
            contar();
        };
    contar();
    botones.aceptar->onClicked = [d, casillas, alAceptar = std::move(alAceptar)] {
        std::vector<bool> cuales;
        for (const ui::CheckBox* casilla : casillas)
            cuales.push_back(casilla->isChecked());
        d->close();
        alAceptar(cuales);
    };
    botones.cancelar->onClicked = [d] { d->close(); };
    return dialogo;
}
