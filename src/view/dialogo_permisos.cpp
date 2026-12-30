#include "view/dialogo_permisos.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>

#include "ui/check_box.h"
#include "ui/switch.h"
#include "view/componentes.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

std::unique_ptr<ui::DialogWindow> crearDialogoPermisos(ui::Window* ventana, const std::string& que, uint32_t modo,
                                                       bool carpetas, std::function<void(uint32_t, bool)> alAceptar)
{
    auto dialogo = std::make_unique<ui::DialogWindow>(ventana, "Permisos", 400);
    ui::DialogWindow* d = dialogo.get();
    auto* c = dialogo->setContent<ui::Column>();
    c->setSpacing(10);
    rotulo(c, que, 600)->setElide(ui::Label::Elide::Middle);

    std::array<ui::CheckBox*, 9> casillas {};
    const auto fila = [&](const char* titulo) {
        auto* f = c->addChild<ui::Row>();
        f->setLayoutHints(ancho());
        f->setSpacing(4);
        rotulo(f, titulo, 500);
        return f;
    };
    const char* const quien[] = {"Dueño", "Grupo", "Los demás"};
    const char* const nombres[] = {"Leer", "Escribir", carpetas ? "Entrar" : "Ejecutar"};
    for (size_t i = 0; i < 3; ++i) {
        auto* f = fila(quien[i]);
        for (size_t k = 0; k < 3; ++k) {
            auto* casilla = casillas[i * 3 + k] = f->addChild<ui::CheckBox>(nombres[k]);
            casilla->setName("permiso:" + std::to_string(i * 3 + k));
            casilla->setLayoutHints(anchoFijo(92));
        }
    }
    auto* octal = campo(fila("En número"), "", "octal", "644");
    octal->parent()->setLayoutHints(anchoFijo(92));
    octal->parent()->children().front()->setVisible(false);
    octal->setInputPurpose(ui::TextPurpose::Digits);
    octal->setMaximumLength(3);
    octal->setValidator([](const std::string& t) { return std::ranges::all_of(t, [](char x) { return x >= '0' && x <= '7'; }); });

    ui::Switch* dentro = nullptr;
    if (carpetas) {
        dentro = c->addChild<ui::Switch>("También a todo lo que contiene");
        dentro->setName("dentro");
        auto* nota = rotulo(c, "Los archivos de dentro solo se podrán ejecutar si ya se podía.", 400, ColorId::DisabledText);
        nota->setFontSize(11);
        nota->setWrap(true);
    }
    const Pie botones = pie(c, "Cambiar");

    const auto leer = [casillas] {
        uint32_t m = 0;
        for (size_t i = 0; i < 9; ++i)
            m |= casillas[i]->isChecked() ? 0400u >> i : 0;
        return m;
    };
    const auto escribir = [octal, leer] {
        char b[8];
        std::snprintf(b, sizeof b, "%03o", leer());
        octal->setText(b);
    };
    for (size_t i = 0; i < 9; ++i) {
        casillas[i]->setChecked(modo & (0400u >> i));
        casillas[i]->onToggled = [escribir](bool) { escribir(); };
    }
    escribir();
    octal->onTextEdited = [octal, casillas, botones] {
        const std::string& t = octal->text();
        botones.aceptar->setEnabled(t.size() == 3);
        if (t.size() != 3)
            return;
        uint32_t m = 0;
        std::from_chars(t.data(), t.data() + t.size(), m, 8);
        for (size_t i = 0; i < 9; ++i)
            casillas[i]->setChecked(m & (0400u >> i));
    };
    for (ui::CheckBox* casilla : casillas) {
        const auto antes = casilla->onToggled;
        casilla->onToggled = [antes, botones](bool si) {
            antes(si);
            botones.aceptar->setEnabled(true);
        };
    }
    const auto aceptar = [=, alAceptar = std::move(alAceptar)] {
        if (octal->text().size() != 3)
            return;
        const uint32_t m = leer();
        const bool todo = dentro && dentro->isChecked();
        d->close();
        alAceptar(m, todo);
    };
    octal->onAccepted = aceptar;
    botones.aceptar->onClicked = aceptar;
    botones.cancelar->onClicked = [d] { d->close(); };
    return dialogo;
}
