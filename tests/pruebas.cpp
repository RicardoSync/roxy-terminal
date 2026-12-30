// Recorre la interfaz sin pantalla y deja capturas en la carpeta que se indique.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "base/application_registry.h"
#include "base/event_loop.h"
#include "controller/aplicacion_controller.h"
#include "dao/memoria_dao.h"
#include "service/abridor.h"
#include "service/archivos_demo.h"
#include "service/llave_demo.h"
#include "service/ssh_demo.h"
#include "service/validacion.h"
#include "ui/application.h"
#include "ui/keys.h"
#include "ui/test_driver.h"
#include "ui/test_input.h"
#include "ui/text_area.h"
#include "util/medidor.h"
#include "util/texto.h"
#include "version.h"
#include "view/dialogo_texto.h"

using namespace cutefish;

namespace {

int fallos = 0;

void comprobar(bool bien, const std::string& que)
{
    if (!bien) {
        ++fallos;
        std::printf("FALLA: %s\n", que.c_str());
    }
}

void fallo(const std::string& m)
{
    ++fallos;
    std::printf("FALLA (interfaz): %s\n", m.c_str());
}

bool espera(const std::function<bool()>& c) { return ui::TestDriver::waitFor(c, std::chrono::seconds(8)); }

namespace fs = std::filesystem;

std::string leer(const fs::path& p)
{
    std::ifstream f(p);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

// Un equipo con un solo editor, que apunta lo que le dan.
fs::path equipoConEditor()
{
    char plantilla[] = "/tmp/roxy-abrir-XXXXXX";
    const fs::path c = mkdtemp(plantilla);
    const auto escribir = [](const fs::path& p, const std::string& t) {
        fs::create_directories(p.parent_path());
        std::ofstream(p) << t;
    };
    escribir(c / "editor.sh", "#!/bin/sh\nprintf '%s' \"$1\" > '" + (c / "abierto").string() + "'\n");
    fs::permissions(c / "editor.sh", fs::perms::owner_all);
    escribir(c / "aplicaciones/editor-prueba.desktop",
             "[Desktop Entry]\nType=Application\nName=Editor\nMimeType=text/plain;\nExec=" + (c / "editor.sh").string() + " %f\n");
    escribir(c / "con espacio.conf", "a=1\n");
    return c;
}

// Se pide nada más arrancar, cuando las aplicaciones aún se están leyendo.
void abrirConEditor()
{
    const fs::path c = equipoConEditor();
    base::EventLoop& bucle = *base::EventLoop::current();
    base::ApplicationRegistry::setInstance(bucle, base::ApplicationRegistry::create(bucle, {(c / "aplicaciones").string()}));
    comprobar(base::ApplicationRegistry::instance().isLoading(), "se piden antes de estar leídas");
    std::string error = "sin contestar";
    abrirArchivo((c / "con espacio.conf").string(), [&](const std::string& e) { error = e; });
    espera([&] { return error != "sin contestar"; });
    comprobar(error.empty(), "encuentra el editor: " + error);
    espera([&] { return !leer(c / "abierto").empty(); });
    comprobar(leer(c / "abierto") == (c / "con espacio.conf").string(), "y le da el archivo");
    fs::remove_all(c);
}

void textos()
{
    comprobar(validacion::puerto("22") == 22 && validacion::puerto("65535") == 65535, "puertos válidos");
    comprobar(validacion::puerto("0") < 0 && validacion::puerto("65536") < 0 && validacion::puerto("2x") < 0
                  && validacion::puerto("") < 0, "puertos no válidos");
    ServidorDto s {0, "", "ejemplo.com", 22, "ana"};
    comprobar(validacion::servidor(s).empty(), "servidor válido");
    s.host = "-oProxyCommand=x";
    comprobar(!validacion::servidor(s).empty(), "un host no puede parecer una opción");
    s.host = "ejemplo.com";
    s.autenticacion = Autenticacion::Llave;
    comprobar(!validacion::servidor(s).empty(), "con llave hay que elegir una");
    comprobar(!validacion::nombreArchivo("..").empty() && !validacion::nombreArchivo("a/b").empty(), "nombres de archivo");
    comprobar(texto::contiene("Web Producción", "produccion"), "la búsqueda ignora acentos");
    comprobar(texto::tamano(790'000'000) == "790 MB" && texto::tamano(860) == "860 B", "tamaños");
    comprobar(texto::duracion(0.2) == "1 s" && texto::duracion(200) == "3 min 20 s" && texto::duracion(3900) == "1 h 5 min", "duraciones");
    {
        using namespace std::chrono_literals;
        Medidor m;
        const Medidor::Reloj::time_point t {};
        m.anotar(0, t);
        comprobar(m.velocidad(t) == 0, "al empezar no se sabe la velocidad");
        for (int i = 1; i <= 100; ++i)
            m.anotar(uint64_t(i) * 1000, t + i * 100ms);
        comprobar(std::abs(m.velocidad(t + 10s) - 10'000) < 500, "velocidad");
        comprobar(m.velocidad(t + 20s) == 0, "parada");
        m.anotar(5, t + 21s);
        comprobar(m.velocidad(t + 22s) == 0, "empezar otra vez");
    }
    comprobar(texto::aUtf32("ñ€😀").size() == 3 && texto::aUtf8(U'😀') == "😀", "UTF-8");
    comprobar(ruta::padre("/home") == "/" && ruta::padre("/a/b") == "/a" && ruta::unir("/", "a") == "/a", "rutas");
}

void daos()
{
    ServidorMemoriaDao d(false);
    const int64_t id = d.guardar({0, "a", "h", 22, "u"}, "secreta");
    ServidorDto s = *d.buscar(id);
    s.etiqueta = "b";
    d.guardar(s, {});
    comprobar(d.listar().size() == 1 && d.contrasena(id) == "secreta", "editar sin contraseña conserva la anterior");
    s.autenticacion = Autenticacion::Llave;
    d.guardar(s, {});
    comprobar(d.contrasena(id).empty(), "al pasar a llave se olvida la contraseña");
    d.eliminar(id);
    comprobar(d.listar().empty(), "eliminar");
}

} // namespace

int main(int argc, char** argv)
{
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    const std::string carpeta = argc > 1 ? argv[1] : "capturas";
    std::filesystem::create_directories(carpeta);
    if (argc > 2 && std::string(argv[2]) == "abrir") {
        abrirConEditor();
        std::puts(fallos ? "Hay fallos" : "Todo bien");
        return fallos ? 1 : 0;
    }
    textos();
    daos();

    ServidorMemoriaDao servidores;
    LlaveMemoriaDao llaves;
    HuellaMemoriaDao huellas;
    PreferenciasMemoriaDao preferencias;
    ComandoMemoriaDao comandos;
    SshDemo ssh;
    ArchivosDemo archivos;
    LlaveDemo servicioLlaves;
    const std::string grupo = argc > 2 ? argv[2] : "";
    if (grupo == "bienvenida")
        for (const ServidorDto& s : servidores.listar())
            servidores.eliminar(s.id);
    AplicacionController a({servidores, llaves, huellas, preferencias, comandos, ssh, archivos, servicioLlaves});
    int salidas = 0;
    a.alSalir = [&] { ++salidas; };
    ui::Window& w = a.ventana().window();
    w.show();
    ui::TestDriver ver(w, fallo);
    ver.setActive(true);
    ver.setKeyboardFocus(true);
    const auto captura = [&](const std::string& nombre) {
        // La última ventana es la de encima: un diálogo o un menú.
        ui::Window* encima = app.windows().back();
        ver.layout();
        w.grab().savePng(carpeta + "/" + nombre + ".png");
        if (encima != &w)
            encima->grab().savePng(carpeta + "/" + nombre + "-dialogo.png");
    };
    const auto enDialogo = [&](auto&& hacer) {
        if (!espera([&] { return ver.dialog() != nullptr; })) {
            fallo("no se abrió el diálogo");
            return;
        }
        ui::TestDriver d(*ver.dialog(), fallo);
        d.layout();
        hacer(d);
    };
    const auto sinDialogo = [&] { return espera([&] { return ver.dialog() == nullptr; }); };
    const auto escribir = [](ui::TestDriver& d, const char* campo, const std::string& t) {
        d.find<ui::TextField>(campo)->setText(t);
    };

    const auto acabar = [] {
        std::puts(fallos ? "Hay fallos" : "Todo bien");
        return fallos ? 1 : 0;
    };
    // Sin servidores: qué es la aplicación y por dónde empezar.
    if (grupo == "bienvenida") {
        const auto logo = [](ui::TestDriver& d) {
            return espera([&] { d.layout(); return d.find<ui::ImageView>("logotipo")->status() == ui::ImageView::Status::Ready; });
        };
        comprobar(logo(ver), "se ve el logotipo");
        comprobar(ver.showsText(version::kDescripcion) && !ver.shows("servidores:buscar"), "y la descripción, sin buscador");
        captura("50-bienvenida");
        ui::Theme::setCurrent(ui::Theme::dark());
        w.resize({820, 520});
        captura("51-bienvenida-minimo-oscuro");
        a.ventana().ajustes().alAcerca();
        enDialogo([&](ui::TestDriver& d) {
            comprobar(logo(d) && d.showsText(version::kDescripcion), "«Acerca de», con logotipo y descripción");
            captura("52-acerca-oscuro");
            d.typeKey(ui::key::Escape);
        });
        comprobar(sinDialogo(), "se cierra");
        ui::Theme::setCurrent(ui::Theme::light());
        a.ventana().ajustes().alAcerca();
        enDialogo([&](ui::TestDriver& d) {
            logo(d);
            captura("53-acerca");
            d.typeKey(ui::key::Escape);
        });
        sinDialogo();
        ver.click("bienvenida:empezar");
        enDialogo([&](ui::TestDriver& d) {
            escribir(d, "host", "ejemplo.com");
            escribir(d, "usuario", "ana");
            d.click("aceptar");
        });
        ver.layout();
        comprobar(sinDialogo() && !ver.shows("bienvenida") && ver.shows("servidores:buscar"), "con el primero, la lista");
        return acabar();
    }
    // Columnas, buscador, ocultos, permisos, repetidos y velocidad.
    if (grupo == "gestor") {
        a.ventana().servidores().alArchivos(1);
        PanelArchivos& l = a.ventana().archivos().local();
        PanelArchivos& r = a.ventana().archivos().remoto();
        espera([&] { ver.layout(); return ver.shows("archivo:logo.svg") && ver.shows("archivo:desplegar.sh"); });
        comprobar(!ver.shows("archivo:.bashrc") && ver.text("remoto:cuenta") == "4 elementos · 2 ocultos", "los ocultos no se ven, y se dice");
        ver.click("remoto:ocultos");
        ver.layout();
        comprobar(ver.shows("archivo:.bashrc") && preferencias.leer().mostrarOcultos, "se muestran, y se recuerda");
        const auto y = [&](const char* n) {
            // En los dos lados puede haber uno; el remoto es el último.
            const ui::View* v = ver.findAll(std::string("archivo:") + n).back();
            return v->mapToWindow({0, 0}).y;
        };
        ver.click("remoto:orden:1");
        ver.layout();
        comprobar(y(".bashrc") < y("desplegar.sh") && y("desplegar.sh") < y("notas.txt") && y("www") < y(".bashrc"), "por tamaño, lo grande antes, tras las carpetas");
        captura("26-por-tamano");
        ver.click("remoto:orden:1");
        ver.layout();
        comprobar(y("notas.txt") < y("desplegar.sh"), "y al revés");
        ver.click("remoto:orden:0");
        ver.click("remoto:orden:0");
        ver.layout();
        comprobar(y("notas.txt") < y("desplegar.sh") && y("www") < y("respaldos"), "por nombre al revés");
        ver.click("remoto:orden:0");
        ver.click("archivo:desplegar.sh");
        ver.typeKey(ui::key::letter('F'), ui::ControlModifier);
        ver.layout();
        comprobar(ver.hasFocus("remoto:filtro"), "Ctrl+F busca");
        ver.typeText("NOTAS");
        ver.layout();
        comprobar(r.seleccion().empty() && ver.text("remoto:cuenta").starts_with("1 elemento"), "se ve lo que coincide, y no queda elegido lo que no se ve");
        ver.find<ui::TextField>("remoto:filtro")->setText("nada así");
        captura("27-buscar");
        comprobar(ver.showsText("Nada coincide con «nada así»"), "sin resultados");
        ver.typeKey(ui::key::Escape);
        ver.layout();
        comprobar(!ver.shows("remoto:filtro") && ver.shows("archivo:desplegar.sh"), "Escape lo cierra");
        ver.click("remoto:ir");
        enDialogo([](ui::TestDriver& d) { d.typeKey(ui::key::Escape); });
        comprobar(sinDialogo(), "Escape cierra el diálogo");

        // Permisos
        r.alPermisos({r.entradas()[0]});
        enDialogo([&](ui::TestDriver& d) {
            captura("28-permisos");
            comprobar(d.find<ui::TextField>("octal")->text().size() == 3, "permisos en número");
            d.find<ui::TextField>("octal")->setText("");
            d.focus("octal");
            d.typeText("7509");
            d.click("permiso:8");
            comprobar(d.text("octal") == "751", "las casillas y el número van juntos: " + d.text("octal"));
            d.click("aceptar");
        });
        const std::string primero = r.entradas()[0].nombre;
        comprobar(sinDialogo() && espera([&] { return r.entradas()[0].modo == 0751; }) && r.entradas()[0].permisos == "rwxr-x--x", "se cambian: " + primero);

        // Repetidos: el remoto ya tiene notas.txt; se añade logo.svg.
        const auto acaban = [&] {
            return espera([&] { return !archivos.transferencias().empty() && std::ranges::all_of(archivos.transferencias(), [](const TransferenciaDto& t) { return t.fase == FaseTransferencia::Lista; }); });
        };
        l.alTransferir({"logo.svg"});
        espera([&] { ver.layout(); return ver.text("transferencia:estado:1").find("/s · ") != std::string::npos; });
        captura("29-velocidad");
        comprobar(ver.text("transferencia:estado:1").find("KB/s") != std::string::npos || ver.text("transferencia:estado:1").find("B/s") != std::string::npos, "velocidad y tiempo restante: " + ver.text("transferencia:estado:1"));
        acaban();
        archivos.limpiar();
        espera([&] { ver.layout(); return ver.findAll("archivo:logo.svg").size() == 2; });
        l.alTransferir({"logo.svg", "notas.txt", "sitio-web"});
        enDialogo([&](ui::TestDriver& d) {
            captura("22-repetidos");
            comprobar(d.showsText("Omitir los 2"), "sin marcar nada, se omiten");
            d.click("repetidos:todos");
            d.layout();
            comprobar(d.showsText("Reemplazar los 2"), "o todos");
            d.click("repetido:0");
            d.layout();
            comprobar(d.showsText("Reemplazar 1, omitir 1"), "o los que se quiera");
            d.click("aceptar");
        });
        comprobar(sinDialogo() && archivos.transferencias().size() == 2, "se copian el nuevo y el marcado");
        comprobar(archivos.transferencias().size() == 2 && archivos.transferencias()[0].origen.ends_with("notas.txt")
                      && archivos.transferencias()[1].origen.ends_with("sitio-web"), "y no el omitido");
        acaban();
        return acabar();
    }
    // Los comandos guardados.
    if (grupo == "comandos") {
        a.ventana().abrirSeccion("comandos");
        captura("40-comandos");
        comprobar(ver.shows("comando:1") && ver.shows("comando:3"), "se listan");
        ver.click("comando:enviar:1");
        comprobar(a.ventana().seccion() == "comandos", "sin terminal no se manda");
        ver.click("comandos:nuevo");
        enDialogo([&](ui::TestDriver& d) {
            d.click("aceptar");
            comprobar(d.shows("error"), "hace falta el comando");
            d.find<ui::TextArea>("orden")->setText("echo uno\necho dos\n");
            captura("41-nuevo-comando");
            d.click("aceptar");
        });
        comprobar(sinDialogo() && comandos.listar().size() == 4 && comandos.listar()[3].nombre == "echo uno", "sin nombre, toma el de la primera línea");
        a.ventana().servidores().alConectar(1);
        VistaTerminal* t = nullptr;
        const auto dice = [&](const char* que) {
            return espera([&] { ver.layout(); t = ver.findAll("terminal").empty() ? nullptr : ver.find<VistaTerminal>("terminal"); return t && t->texto().find(que) != std::string::npos; });
        };
        comprobar(dice("Escribe ayuda"), "se conecta");
        ver.typeKey(ui::key::letter('P'), ui::ControlModifier | ui::ShiftModifier);
        captura("42-menu-comandos");
        comprobar(a.ventana().terminales().alPedirComandos().size() == 4, "en el menú, los de este servidor");
        comprobar(ver.choosePopupItem("Quién soy") && dice("$ whoami\ndeploy"), "se ejecuta");
        ver.click("terminal:comandos");
        comprobar(ver.choosePopupItem("echo uno") && dice("\nuno\n") && dice("\ndos\n"), "con varias líneas");
        a.ventana().comandos().alEnviar({9, "x", "echo tres", 0, false});
        comprobar(dice("$ echo tres") && t->texto().find("\ntres") == std::string::npos, "o solo se escribe");
        a.ventana().comandos().alEnviar({9, "x", "echo ajeno", 2, true});
        comprobar(t->texto().find("ajeno") == std::string::npos, "el de otro servidor no se manda");
        a.ventana().comandos().alEliminar(comandos.listar()[3]);
        enDialogo([&](ui::TestDriver& d) { d.clickText("Eliminar"); });
        comprobar(sinDialogo() && comandos.listar().size() == 3, "se elimina");
        return acabar();
    }

    // Elegir varios archivos: en su propio grupo, a la vez que lo demás.
    if (grupo == "seleccion") {
        a.ventana().abrirSeccion("archivos");
        ver.layout();
        // La primera lectura de la carpeta llega sola; que no pise la de aquí.
        espera([&] { ver.layout(); return ver.shows("archivo:logo.svg"); });
        PanelArchivos& p = a.ventana().archivos().local();
        ListadoDto muchos;
        for (int i = 100; i < 180; ++i)
            muchos.entradas.push_back({.nombre = "f" + std::to_string(i), .carpeta = false});
        p.setCarpeta("/muchos", muchos);
        ver.layout();
        ver.setKeyboardFocus(true);
        const auto en = [&](const std::string& n, double x) {
            const ui::RectF f = ver.frame("archivo:" + n);
            return ui::PointF {f.x + x, f.y + f.height / 2};
        };
        const auto arrastrar = [&](ui::PointF de, ui::PointF hasta, uint32_t teclas = 0) {
            ui::TestInput::movePointer(w, de);
            ui::TestInput::press(w, de, ui::MouseButton::Left, teclas);
            ui::TestInput::movePointer(w, {(de.x + hasta.x) / 2, (de.y + hasta.y) / 2});
            ui::TestInput::movePointer(w, hasta);
            ver.layout();
        };
        const auto son = [&](std::vector<std::string> n) { return p.seleccion() == n; };
        arrastrar(en("f101", 150), en("f104", 60));
        captura("25-marco");
        comprobar(son({"f101", "f102", "f103", "f104"}), "el marco elige las filas que toca");
        ui::TestInput::movePointer(w, en("f102", 60));
        comprobar(son({"f101", "f102"}), "y suelta las que deja");
        ui::TestInput::release(w, en("f102", 60));
        comprobar(son({"f101", "f102"}), "al soltar se conservan");
        arrastrar(en("f105", 150), en("f106", 60), ui::ControlModifier);
        ui::TestInput::release(w, en("f106", 60));
        comprobar(son({"f101", "f102", "f105", "f106"}), "con Ctrl el marco añade");
        ver.typeKey(ui::key::letter('A'), ui::ControlModifier);
        comprobar(p.seleccion().size() == 80, "Ctrl+A elige todo");
        ver.typeKey(ui::key::Escape);
        comprobar(p.seleccion().empty(), "Escape lo suelta");
        ver.click("archivo:f102");
        ver.typeKey(ui::key::Down, ui::ShiftModifier);
        ver.typeKey(ui::key::Down, ui::ShiftModifier);
        comprobar(son({"f102", "f103", "f104"}), "Mayús y flechas extienden");
        ver.typeKey(ui::key::Up, ui::ShiftModifier);
        comprobar(son({"f102", "f103"}), "y encogen");
        ver.typeKey(ui::key::End);
        ver.layout();
        comprobar(son({"f179"}) && ver.shows("archivo:f179"), "Fin va a la última");
        ver.typeKey(ui::key::Home);
        ver.layout();
        // Fuera de la lista se desplaza sola, aunque la fila pulsada ya no se vea.
        arrastrar(en("f103", 150), {en("f103", 150).x, ver.frame("local:zona").bottom() + 60});
        comprobar(espera([&] { ver.layout(); return p.seleccion().size() == 77; }), "el marco desplaza la lista");
        ui::TestInput::movePointer(w, {en("f179", 150).x, ver.frame("local:zona").y - 60});
        comprobar(espera([&] { ver.layout(); return son({"f100", "f101", "f102", "f103"}); }), "y vuelve");
        ui::TestInput::release(w, {en("f100", 150).x, ver.frame("local:zona").y - 60});
        comprobar(son({"f100", "f101", "f102", "f103"}), "suelta fuera");
        std::vector<std::string> borrar;
        const auto antes = p.alEliminar;
        p.alEliminar = [&](const std::vector<std::string>& n) { borrar = n; };
        ver.typeKey(ui::key::Delete);
        p.alEliminar = antes;
        comprobar(borrar.size() == 4, "Supr pide eliminar lo elegido");
        return acabar();
    }

    // Servidores
    captura("01-servidores");
    comprobar(ver.shows("servidor:1") && ver.shows("servidor:4"), "se ven los servidores");
    ver.find<ui::TextField>("servidores:buscar")->setText("produccion");
    ver.layout();
    comprobar(ver.shows("servidor:1") && ver.findAll("servidor:2").empty(), "el buscador filtra");
    ver.find<ui::TextField>("servidores:buscar")->setText("nada de esto");
    captura("02-sin-resultados");
    ver.find<ui::TextField>("servidores:buscar")->setText("");
    ver.click("servidores:nuevo");
    enDialogo([&](ui::TestDriver& d) {
        captura("03-nuevo-servidor");
        d.click("aceptar");
        d.layout();
        comprobar(d.shows("error"), "sin host hay un error");
        captura("04-error");
        escribir(d, "host", "nuevo.example.com");
        escribir(d, "usuario", "ana");
        escribir(d, "puerto", "99999");
        d.click("aceptar");
        comprobar(d.text("error").find("puerto") != std::string::npos, "se rechaza el puerto");
        escribir(d, "puerto", "2200");
        escribir(d, "contrasena", "secreta");
        d.click("aceptar");
    });
    comprobar(sinDialogo() && servidores.listar().size() == 5 && servidores.contrasena(5) == "secreta", "se crea el servidor");
    a.ventana().servidores().alEditar(1);
    enDialogo([&](ui::TestDriver& d) {
        captura("05-editar-con-llave");
        escribir(d, "etiqueta", "Web");
        d.click("aceptar");
    });
    comprobar(sinDialogo() && servidores.buscar(1)->etiqueta == "Web", "se edita");
    a.ventana().servidores().alEliminar(5);
    enDialogo([&](ui::TestDriver& d) {
        captura("06-eliminar");
        d.clickText("Eliminar");
    });
    comprobar(espera([&] { return servidores.listar().size() == 4; }) && sinDialogo(), "se elimina");
    ver.layout();
    ver.click("servidor:menu:1");
    captura("07-menu");
    ver.choosePopupItem("Duplicar");
    comprobar(espera([&] { return servidores.listar().size() == 5; }), "se duplica");

    // Terminales
    a.ventana().abrirSeccion("terminales");
    captura("10-sin-sesiones");
    a.ventana().abrirSeccion("servidores");
    ver.layout();
    ver.click("servidor:1");
    captura("11-conectando");
    PaginaTerminales& t = a.ventana().terminales();
    const auto terminal = [&] {
        for (auto* v : ver.findAll<VistaTerminal>("terminal")) {
            if (v->parent()->isVisible())
                return v;
        }
        return static_cast<VistaTerminal*>(nullptr);
    };
    comprobar(espera([&] { return terminal()->texto().find("demostración") != std::string::npos; }), "servidor conocido: entra sin preguntar");
    ver.layout();
    comprobar(terminal()->hasFocus(), "la terminal tiene el foco");
    ver.typeText("echo ñandú");
    ver.typeKey(ui::key::BackSpace);
    ver.typeKey(ui::key::Return);
    ver.typeText("colores");
    ver.typeKey(ui::key::Return);
    ver.typeText("ls");
    ver.typeKey(ui::key::Return);
    captura("12-terminal");
    comprobar(terminal()->texto().find("\nñand\n") != std::string::npos, "se escribe y se borra");
    comprobar(ui::FontMetrics({VistaTerminal::fuente({}), 11}).fixedPitch(), "la fuente es de ancho fijo");
    const int columnas = terminal()->pantalla().columnas;
    w.resize({1300, 760});
    ver.layout();
    comprobar(terminal()->pantalla().columnas > columnas, "la terminal crece con la ventana");
    w.resize({1060, 700});
    ver.layout();
    comprobar(terminal()->pantalla().columnas == columnas && terminal()->texto().find("ñand") != std::string::npos, "y encoge sin perder el texto");

    a.ventana().servidores().alConectar(3);
    a.ventana().servidores().alConectar(2);
    enDialogo([&](ui::TestDriver& d) {
        captura("13-huella-nueva");
        d.clickText("Confiar");
    });
    comprobar(espera([&] { return huellas.buscar("casa.example.net", 22).has_value(); }), "la huella aceptada se guarda");
    comprobar(espera([&] { return ver.dialog() && ui::TestDriver(*ver.dialog(), fallo).showsText("Confiar igualmente"); }), "la segunda pregunta espera a la primera");
    enDialogo([&](ui::TestDriver& d) {
        captura("14-huella-cambiada");
        d.clickText("Cancelar");
    });
    comprobar(sinDialogo() && huellas.buscar("192.0.2.20", 2222)->huella == "SHA256:DEMOhuella-anterior", "rechazar no cambia la huella");
    a.ventana().servidores().alConectar(4);
    comprobar(espera([&] { return ver.showsText("No se pudo conectar"); }), "el error se muestra");
    captura("15-error-conexion");
    comprobar(!terminal()->pantalla().cursorVisible, "sin conexión no hay cursor");
    const int ultima = t.actual();
    ver.click("sesion:cerrar");
    comprobar(espera([&] { return t.actual() != ultima; }), "se cierra la pestaña fallida");

    w.onCloseRequested();
    enDialogo([&](ui::TestDriver& d) { d.clickText("Cancelar"); });
    comprobar(sinDialogo() && salidas == 0, "salir con sesiones pregunta antes");

    // Historial, selección y teclas, con la sesión de demostración.
    a.ventana().terminales().elegir(1);
    ver.layout();
    for (int i = 0; i < 40; ++i) {
        ver.typeText("echo fila" + std::to_string(i));
        ver.typeKey(ui::key::Return);
    }
    comprobar(terminal()->pantalla().historial > 40 && terminal()->pantalla().subidas == 0, "hay historial");
    comprobar(terminal()->texto().find("ñand") == std::string::npos, "lo antiguo sale por arriba");
    ver.typeKey(ui::key::Home, ui::ShiftModifier);
    comprobar(terminal()->texto().find("Sesión de demostración") != std::string::npos, "se sube hasta el principio");
    captura("16-historial");
    terminal()->alDesplazar(3);
    const PosicionDto tope {terminal()->pantalla().primera - 3, 0};
    const std::string todoTexto = terminal()->alLeer(tope, {tope.linea + 200, 0});
    comprobar(todoTexto.find("Sesión de") == 0 && todoTexto.find("\nfila39\n") != std::string::npos, "se puede leer más de lo que se ve");
    ver.typeText("x");
    comprobar(terminal()->pantalla().subidas == 0, "al escribir se vuelve al final");

    // Archivos
    a.ventana().abrirSeccion("archivos");
    ver.layout();
    comprobar(ver.shows("archivo:logo.svg"), "se lista este equipo");
    captura("20-archivos-sin-servidor");
    comprobar(ver.frame("local").x >= 215 && ver.frame("remoto").right() <= 1045, "los paneles dejan margen");
    a.ventana().servidores().alArchivos(1);
    comprobar(espera([&] { ver.layout(); return ver.shows("archivo:desplegar.sh"); }), "se lista el servidor");
    ver.click("archivo:logo.svg");
    ver.click("local:transferir");
    ver.click("archivo:Descargas");
    ver.click("local:transferir");
    ver.click("archivo:sitio-web");
    ver.click("local:transferir");
    espera([&] { return archivos.transferencias()[0].hechos > 1000; });
    captura("21-transferencias");
    comprobar(archivos.transferencias().size() == 3 && archivos.transferencias()[2].fase == FaseTransferencia::EnCola, "la tercera espera en la cola");
    archivos.cancelar(2);
    comprobar(espera([&] { return archivos.transferencias()[2].fase == FaseTransferencia::Lista; }), "las transferencias acaban");
    comprobar(espera([&] { ver.layout(); return ver.findAll("archivo:logo.svg").size() == 2; }), "y aparecen en el destino");
    const auto& remotas = a.ventana().archivos().remoto().entradas();
    comprobar(std::ranges::find(remotas, "Descargas", &EntradaDto::nombre) == remotas.end(), "la cancelada no llega");
    a.ventana().archivos().local().alTransferir({"logo.svg"});
    enDialogo([&](ui::TestDriver& d) {
        captura("22-reemplazar");
        d.clickText("Cancelar");
    });
    comprobar(sinDialogo() && archivos.transferencias().size() == 3, "no se reemplaza sin permiso");
    ver.layout();
    ver.click("local:nueva");
    enDialogo([&](ui::TestDriver& d) {
        escribir(d, "texto", "a/b");
        d.click("aceptar");
        comprobar(d.shows("error"), "nombre de carpeta no válido");
        escribir(d, "texto", "Nueva");
        captura("23-nueva-carpeta");
        d.click("aceptar");
    });
    comprobar(espera([&] { ver.layout(); return ver.shows("archivo:Nueva"); }), "se crea la carpeta");
    a.ventana().archivos().local().alAbrir("/home/demo/Nueva");
    comprobar(espera([&] { ver.layout(); return ver.showsText("Carpeta vacía"); }), "se abre vacía");
    a.ventana().archivos().remoto().alAbrir("/root");
    comprobar(espera([&] { ver.layout(); return ver.showsText("No tienes permiso para abrir esta carpeta."); }), "error de permisos");
    ver.click("cola:limpiar");
    comprobar(espera([&] { return archivos.transferencias().empty(); }), "se limpia la cola");
    captura("24-vacia-y-sin-permiso");

    // Llaves, conocidos y ajustes
    a.ventana().abrirSeccion("llaves");
    captura("30-llaves");
    ver.click("llaves:generar");
    enDialogo([&](ui::TestDriver& d) {
        escribir(d, "nombre", "Portátil");
        escribir(d, "frase", "una");
        d.click("aceptar");
        comprobar(d.text("error") == "Las frases no coinciden.", "se comprueba la frase");
        captura("31-generar");
        escribir(d, "repetir", "una");
        d.click("aceptar");
    });
    comprobar(sinDialogo() && llaves.listar().size() == 2 && llaves.listar()[1].conFrase, "se genera la llave");
    ver.layout();
    ver.click("llave:instalar:2");
    ver.choosePopupItem("Base de datos");
    enDialogo([&](ui::TestDriver& d) { d.clickText("Usar la llave"); });
    comprobar(espera([&] { return servidores.buscar(2)->llaveId == 2; }) && sinDialogo(), "una llave se instala y se usa");
    ver.layout();
    ver.click("llave:eliminar:1");
    comprobar(ver.dialog() == nullptr && llaves.listar().size() == 2, "una llave en uso no se elimina");
    captura("32-en-uso");
    a.ventana().abrirSeccion("huellas");
    captura("33-conocidos");
    a.ventana().abrirSeccion("ajustes");
    captura("34-ajustes");
    a.ventana().ajustes().alAcerca();
    enDialogo([&](ui::TestDriver& d) {
        comprobar(d.showsText(version::kNumero) && d.showsText(version::kDesarrollador), "«Acerca de» muestra los datos");
        captura("39-acerca");
    });
    a.ventana().mostrarDialogo(crearDialogoTexto(&w, "x", "x", "", "x", [](const std::string&) { return std::string(); }));
    enDialogo([&](ui::TestDriver& d) { d.click("aceptar"); });
    comprobar(sinDialogo(), "los diálogos se cierran");
    PreferenciasDto p = preferencias.leer();
    p.esquema = 3;
    p.tamanoFuente = 15;
    a.ventana().ajustes().setPreferencias(p);
    a.ventana().ajustes().alCambiar(p);
    captura("35-ajustes-dracula");
    a.ventana().abrirSeccion("terminales");
    ui::Theme::setCurrent(ui::Theme::dark());
    captura("36-terminal-oscuro");
    a.ventana().abrirSeccion("archivos");
    captura("37-archivos-oscuro");
    a.ventana().abrirSeccion("servidores");
    w.resize({820, 520});
    captura("38-minimo-oscuro");

    std::printf(fallos ? "%d fallos\n" : "Todo bien\n", fallos);
    return fallos ? 1 : 0;
}
