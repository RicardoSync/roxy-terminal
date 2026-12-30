#include "view/pagina_comandos.h"

#include "view/vista_terminal.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

PaginaComandos::PaginaComandos()
{
    auto* nuevo = cabecera(this, "Comandos")->addChild<ui::DialogButton>("Nuevo comando", true);
    nuevo->setName("comandos:nuevo");
    m_vacio = addChild<Vacio>("tx-comando", "Aún no hay comandos",
                              "Guarda los que más usas y mándalos a una terminal con un clic.", "Nuevo comando");
    nuevo->onClicked = m_vacio->alPulsar = [this] {
        if (alNuevo)
            alNuevo();
    };
    m_lista = addChild<ui::Column>();
    m_lista->setLayoutHints(todo());
    m_filas = desplazable(m_lista);
    setComandos({});
}

void PaginaComandos::setComandos(const std::vector<Fila>& filas)
{
    vaciar(m_filas);
    for (const Fila& f : filas) {
        const ComandoDto& c = f.comando;
        const std::string clave = std::to_string(c.id);
        auto* t = m_filas->addChild<Tarjeta>();
        t->setName("comando:" + clave);
        t->setToolTip(c.orden);
        t->alPulsar = [this, c] {
            if (alEditar)
                alEditar(c);
        };
        t->addChild<Insignia>("tx-comando", ui::accent::pink, 38);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, c.nombre, 600);
        const size_t salto = c.orden.find('\n');
        auto* orden = rotulo(textos, salto == std::string::npos ? c.orden : c.orden.substr(0, salto) + " …", 400, ColorId::DisabledText);
        orden->setFontFamily(VistaTerminal::fuente({}));
        rotulo(textos, f.donde + (c.ejecutar ? " · Se ejecuta al elegirlo" : " · Solo se escribe"), 400, ColorId::DisabledText)
            ->setFontSize(11);
        const auto boton = [&](const char* glifo, const char* ayuda, const char* id, std::function<void(const ComandoDto&)>& que) {
            auto* b = t->addChild<BotonIcono>(glifo, ayuda);
            b->setName(std::string("comando:") + id + ":" + clave);
            b->alPulsar = [&que, c] {
                if (que)
                    que(c);
            };
        };
        boton("tx-terminal", "Mandar a la terminal actual", "enviar", alEnviar);
        boton("tx-eliminar", "Eliminar", "eliminar", alEliminar);
    }
    m_vacio->setVisible(filas.empty());
    m_lista->setVisible(!filas.empty());
}
