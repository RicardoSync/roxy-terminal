#include "view/pagina_servidores.h"

#include "util/texto.h"

using namespace cutefish;
using namespace componentes;
using ui::ColorId;

PaginaServidores::PaginaServidores()
{
    m_cabecera = cabecera(this, "Servidores");
    m_buscador = m_cabecera->addChild<ui::SearchField>("Buscar");
    m_buscador->setName("servidores:buscar");
    m_buscador->setLayoutHints(anchoFijo(200));
    m_buscador->onTextChanged = [this] { mostrar(); };
    auto* nuevo = m_cabecera->addChild<ui::DialogButton>("Nuevo servidor", true);
    nuevo->setName("servidores:nuevo");
    nuevo->onClicked = [this] {
        if (alNuevo)
            alNuevo();
    };
    m_vacio = addChild<Vacio>("tx-servidor", "Sin resultados", "");
    m_bienvenida = addChild<Bienvenida>();
    m_bienvenida->alEmpezar = [this] {
        if (alNuevo)
            alNuevo();
    };
    m_lista = addChild<ui::Column>();
    m_lista->setLayoutHints(todo());
    m_rejilla = desplazable(m_lista)->addChild<Rejilla>(270, 76, 12);
    mostrar();
}

void PaginaServidores::setServidores(std::vector<ServidorDto> servidores)
{
    m_servidores = std::move(servidores);
    mostrar();
}

void PaginaServidores::prepararMenu(int64_t id)
{
    const auto opcion = [&](const char* titulo, std::function<void(int64_t)>& que) {
        m_menu.addItem(titulo, [&que, id] {
            if (que)
                que(id);
        });
    };
    m_menu.clear();
    opcion("Conectar", alConectar);
    opcion("Abrir archivos (SFTP)", alArchivos);
    m_menu.addSeparator();
    opcion("Editar…", alEditar);
    opcion("Duplicar", alDuplicar);
    opcion("Eliminar…", alEliminar);
}

void PaginaServidores::mostrar()
{
    const ui::Color colores[] = {ui::accent::blue, ui::accent::green, ui::accent::purple, ui::accent::orange,
                                 ui::accent::pink, ui::accent::red};
    vaciar(m_rejilla);
    const std::string busca = texto::recortar(m_buscador->text());
    for (const ServidorDto& s : m_servidores) {
        if (!texto::contiene(s.etiqueta + "\n" + s.direccion(), busca))
            continue;
        auto* t = m_rejilla->addChild<Tarjeta>();
        const std::string clave = std::to_string(s.id);
        t->setName("servidor:" + clave);
        t->setToolTip("Conectar con " + s.nombre());
        t->addChild<Insignia>("tx-servidor", colores[size_t(s.id) % std::size(colores)], 42);
        auto* textos = t->addChild<ui::Column>();
        textos->setLayoutHints(ancho());
        textos->setSpacing(1);
        rotulo(textos, s.nombre(), 600);
        rotulo(textos, s.direccion(), 400, ColorId::DisabledText)->setElide(ui::Label::Elide::Middle);
        rotulo(textos, s.ultimaConexion == 0 ? "Sin conexiones" : texto::cuando(s.ultimaConexion), 400, ColorId::DisabledText)
            ->setFontSize(11);
        auto* mas = t->addChild<BotonIcono>("tx-menu", "Opciones");
        mas->setName("servidor:menu:" + clave);
        mas->alPulsar = [this, mas, id = s.id] {
            prepararMenu(id);
            m_menu.popupFor(mas);
        };
        t->alPulsar = [this, id = s.id] {
            if (alConectar)
                alConectar(id);
        };
        t->alMenu = [this, id = s.id](ui::PointF donde) {
            prepararMenu(id);
            m_menu.popup(window(), donde);
        };
    }
    const bool nada = m_rejilla->children().empty();
    const bool cero = m_servidores.empty();
    m_cabecera->setVisible(!cero);
    m_bienvenida->setVisible(cero);
    m_vacio->setVisible(nada && !cero);
    m_vacio->setTextos("Sin resultados", "Ningún servidor coincide con «" + busca + "».");
    m_lista->setVisible(!nada);
}
