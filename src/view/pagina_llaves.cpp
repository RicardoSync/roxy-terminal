#include "view/pagina_llaves.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

PaginaLlaves::PaginaLlaves()
{
    auto* arriba = cabecera(this, "Llaves");
    auto* importar = arriba->addChild<ui::DialogButton>("Importar…");
    importar->setName("llaves:importar");
    importar->onClicked = [this] {
        if (alImportar)
            alImportar();
    };
    auto* generar = arriba->addChild<ui::DialogButton>("Generar llave", true);
    generar->setName("llaves:generar");
    generar->onClicked = [this] {
        if (alGenerar)
            alGenerar();
    };
    m_vacio = addChild<Vacio>("tx-llave", "Aún no hay llaves",
                              "Con una llave entras a tus servidores sin escribir la contraseña.");
    m_lista = addChild<ui::Column>();
    m_lista->setLayoutHints(todo());
    m_filas = desplazable(m_lista);
}

void PaginaLlaves::setLlaves(const std::vector<LlaveDto>& llaves)
{
    vaciar(m_filas);
    for (const LlaveDto& l : llaves) {
        auto* t = m_filas->addChild<Tarjeta>();
        const std::string clave = std::to_string(l.id);
        t->setName("llave:" + clave);
        t->addChild<Insignia>("tx-llave", ui::accent::orange, 38);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, l.nombre, 600);
        rotulo(textos, l.huella, 400, ColorId::DisabledText)->setElide(ui::Label::Elide::Middle);
        rotulo(textos, std::string(nombreTipo(l.tipo)) + " · " + (l.conFrase ? "Con frase de paso" : "Sin frase de paso")
                   + " · " + l.creada, 400, ColorId::DisabledText)->setFontSize(11);
        auto* instalar = t->addChild<BotonIcono>("tx-subida", "Instalar en un servidor, para entrar con ella");
        instalar->setName("llave:instalar:" + clave);
        instalar->alPulsar = [this, instalar, l] {
            const auto servidores = alPedirServidores ? alPedirServidores() : std::vector<ServidorDto>();
            m_menu.clear();
            for (const ServidorDto& s : servidores)
                m_menu.addItem(s.nombre(), [this, l, id = s.id] {
                    if (alInstalar)
                        alInstalar(l, id);
                });
            if (!servidores.empty())
                m_menu.popupFor(instalar);
        };
        auto* copiar = t->addChild<BotonIcono>("tx-copiar", "Copiar la llave pública");
        copiar->setName("llave:copiar:" + clave);
        copiar->alPulsar = [this, l] {
            if (alCopiar)
                alCopiar(l);
        };
        auto* eliminar = t->addChild<BotonIcono>("tx-eliminar", "Eliminar");
        eliminar->setName("llave:eliminar:" + clave);
        eliminar->alPulsar = [this, l] {
            if (alEliminar)
                alEliminar(l);
        };
    }
    m_vacio->setVisible(llaves.empty());
    m_lista->setVisible(!llaves.empty());
}
