#include "view/pagina_huellas.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

PaginaHuellas::PaginaHuellas()
{
    cabecera(this, "Servidores conocidos");
    m_vacio = addChild<Vacio>("tx-huella", "Aún no hay servidores conocidos",
                              "Al aceptar la identidad de un servidor se guarda aquí, y te avisamos si cambia.");
    m_lista = addChild<ui::Column>();
    m_lista->setLayoutHints(todo());
    m_filas = desplazable(m_lista);
}

void PaginaHuellas::setHuellas(const std::vector<HuellaDto>& huellas)
{
    vaciar(m_filas);
    for (const HuellaDto& h : huellas) {
        auto* t = m_filas->addChild<Tarjeta>();
        const std::string clave = h.host + ":" + std::to_string(h.puerto);
        t->setName("huella:" + clave);
        t->addChild<Insignia>("tx-huella", ui::accent::green, 38);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, clave, 600);
        rotulo(textos, h.huella, 400, ColorId::DisabledText)->setElide(ui::Label::Elide::Middle);
        rotulo(textos, h.tipo + " · Aceptada el " + h.fecha, 400, ColorId::DisabledText)->setFontSize(11);
        auto* eliminar = t->addChild<BotonIcono>("tx-eliminar", "Olvidar");
        eliminar->setName("huella:eliminar:" + clave);
        eliminar->alPulsar = [this, h] {
            if (alEliminar)
                alEliminar(h);
        };
    }
    m_vacio->setVisible(huellas.empty());
    m_lista->setVisible(!huellas.empty());
}
