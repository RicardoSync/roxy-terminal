#include "controller/archivos_controller.h"

#include <algorithm>

#include "service/validacion.h"
#include "util/texto.h"
#include "view/dialogo_permisos.h"
#include "view/dialogo_repetidos.h"
#include "view/dialogo_texto.h"

namespace {
constexpr const char* kElige = "Elige un servidor para ver sus archivos.";
}

ArchivosController::ArchivosController(Ventana& ventana, ArchivosService& archivos, ServidorDao& servidores,
                                       HuellasController& huellas, AjustesController& ajustes, AbrirArchivo abridor)
    : m_ventana(ventana)
    , m_archivos(archivos)
    , m_servidores(servidores)
    , m_huellas(huellas)
    , m_abrir(abridor)
    , m_edicion(ventana, archivos, servidores, std::move(abridor))
    , m_ocultos(ajustes.preferencias().mostrarOcultos)
{
    PaginaArchivos& p = ventana.archivos();
    preparar(p.local(), true);
    preparar(p.remoto(), false);
    p.setOcultos(m_ocultos);
    p.local().alOcultos = p.remoto().alOcultos = [this, &p, &ajustes] {
        m_ocultos = !m_ocultos;
        p.setOcultos(m_ocultos);
        ajustes.setMostrarOcultos(m_ocultos);
    };
    p.alElegirServidor = [this](int64_t id) { abrir(id); };
    p.alCancelar = [this](int64_t id) { m_archivos.cancelar(id); };
    p.alReintentar = [this](int64_t id) { m_archivos.reintentar(id); };
    p.alLimpiar = [this] { luego([this] { m_archivos.limpiar(); }); };
    m_archivos.alCambiar = [this] { m_ventana.archivos().setTransferencias(m_archivos.transferencias()); };
    m_archivos.alCompletar = [this](const TransferenciaDto& t) {
        const bool local = t.sentido == Sentido::Bajada;
        if ((local || t.servidorId == m_servidor) && panel(local).carpeta() == ruta::padre(t.destino))
            listar(local, panel(local).carpeta());
        m_edicion.acabo(t);
    };
    m_archivos.alPedirHuella = [this](const HuellaDto& h, std::function<void(bool)> responder) {
        m_huellas.comprobar(h, std::move(responder));
    };
    m_archivos.alPedirSecreto = [this](int64_t id, const std::string& pregunta,
                                       std::function<void(std::optional<std::string>)> responder) {
        const auto s = m_servidores.buscar(id);
        m_ventana.pedirSecreto("Archivos de «" + (s ? s->nombre() : "") + "»",
                               (s ? s->direccion() + " · " : "") + pregunta, "Continuar", std::move(responder));
    };
    listar(true, {});
    p.remoto().setAviso(kElige);
    refrescar();
}

void ArchivosController::preparar(PanelArchivos& p, bool esLocal)
{
    p.alAbrir = [this, esLocal](const std::string& r) { listar(esLocal, r); };
    p.alTransferir = [this, esLocal](const std::vector<std::string>& n) { transferir(esLocal, n); };
    p.alRecibir = [this, esLocal] { transferir(!esLocal, panel(!esLocal).seleccion()); };
    if (!esLocal)
        p.alSoltar = [this](const std::vector<std::string>& r) { encolar(Sentido::Subida, r); };
    p.alAbrirArchivo = [this, esLocal](const EntradaDto& e) { abrirArchivo(esLocal, e); };
    p.alPermisos = [this, esLocal](const std::vector<EntradaDto>& e) { permisos(esLocal, e); };
    p.alIr = [this, esLocal] { pedirRuta(esLocal); };
    p.alCrearCarpeta = [this, esLocal] { pedirNombre(esLocal, {}); };
    p.alRenombrar = [this, esLocal](const std::string& n) { pedirNombre(esLocal, n); };
    p.alEliminar = [this, esLocal](const std::vector<std::string>& n) { eliminar(esLocal, n); };
}

PanelArchivos& ArchivosController::panel(bool esLocal)
{
    return esLocal ? m_ventana.archivos().local() : m_ventana.archivos().remoto();
}

SistemaArchivos* ArchivosController::lado(bool esLocal)
{
    if (esLocal)
        return &m_archivos.local();
    return m_servidor ? &m_archivos.remoto(m_servidor) : nullptr;
}

void ArchivosController::abrir(int64_t id)
{
    if (!m_servidores.buscar(id))
        return;
    m_ventana.abrirSeccion("archivos");
    // Volver a elegir el mismo sirve para reintentar si no se pudo abrir.
    if (id == m_servidor && !panel(false).carpeta().empty())
        return;
    m_servidor = id;
    refrescar();
    panel(false).setAviso("Conectando…");
    listar(false, {});
}

void ArchivosController::refrescar()
{
    if (m_servidor && !m_servidores.buscar(m_servidor)) {
        m_servidor = 0;
        ++m_pedido[0];
        panel(false).setAviso(kElige);
    }
    m_ventana.archivos().setServidores(m_servidores.listar(), m_servidor);
}

void ArchivosController::listar(bool esLocal, const std::string& carpeta)
{
    SistemaArchivos* s = lado(esLocal);
    if (!s)
        return;
    const int pedido = ++m_pedido[esLocal];
    s->listar(carpeta, [this, esLocal, pedido, carpeta](ListadoDto l) {
        if (pedido != m_pedido[esLocal])
            return;
        const std::string cual = l.carpeta.empty() ? carpeta : l.carpeta;
        PanelArchivos& p = panel(esLocal);
        if (cual.empty())
            p.setAviso(l.error, true);
        else if (!l.error.empty() && !p.carpeta().empty() && cual != p.carpeta())
            m_ventana.avisar(l.error); // sigue donde estaba
        else
            p.setCarpeta(cual, l);
    });
}

SistemaArchivos::AlTerminar ArchivosController::alTerminar(bool esLocal)
{
    return [this, esLocal](const std::string& error) {
        if (!error.empty())
            m_ventana.avisar(error);
        listar(esLocal, panel(esLocal).carpeta());
    };
}

bool ArchivosController::transfiriendo() const
{
    return std::ranges::any_of(m_archivos.transferencias(), [](const TransferenciaDto& t) {
        return t.fase == FaseTransferencia::EnCola || t.fase == FaseTransferencia::Activa;
    });
}

void ArchivosController::transferir(bool desdeLocal, const std::vector<std::string>& nombres)
{
    std::vector<std::string> rutas;
    for (const std::string& n : nombres)
        rutas.push_back(ruta::unir(panel(desdeLocal).carpeta(), n));
    encolar(desdeLocal ? Sentido::Subida : Sentido::Bajada, rutas);
}

void ArchivosController::encolar(Sentido sentido, const std::vector<std::string>& rutas)
{
    const auto servidor = m_servidores.buscar(m_servidor);
    if (rutas.empty())
        return;
    const PanelArchivos& destino = panel(sentido == Sentido::Bajada);
    if (!servidor || destino.carpeta().empty()) {
        m_ventana.avisar("Elige antes un servidor.");
        return;
    }
    std::vector<TransferenciaDto> nuevas;
    std::vector<RepetidoDto> repetidos;
    std::vector<size_t> cuales; // qué nueva es cada repetido
    const PanelArchivos& fuente = panel(sentido == Sentido::Subida);
    const auto describir = [](const EntradaDto& e) {
        return e.carpeta ? "carpeta" : texto::tamano(e.tamano) + (e.modificado.empty() ? "" : ", " + e.modificado);
    };
    for (const std::string& r : rutas) {
        TransferenciaDto t;
        t.sentido = sentido;
        t.servidorId = servidor->id;
        t.servidor = servidor->nombre();
        t.origen = r;
        t.destino = ruta::unir(destino.carpeta(), ruta::nombre(r));
        nuevas.push_back(t);
        const std::string nombre = ruta::nombre(r);
        const auto hay = std::ranges::find(destino.entradas(), nombre, &EntradaDto::nombre);
        if (hay == destino.entradas().end())
            continue;
        RepetidoDto repetido {nombre, "Allí: " + describir(*hay), hay->carpeta};
        // De otra aplicación solo se sabe la ruta.
        const auto nuevo = std::ranges::find(fuente.entradas(), nombre, &EntradaDto::nombre);
        if (nuevo != fuente.entradas().end() && ruta::padre(r) == fuente.carpeta())
            repetido.detalle += " · Nuevo: " + describir(*nuevo);
        repetidos.push_back(std::move(repetido));
        cuales.push_back(nuevas.size() - 1);
    }
    const auto seguir = [this, nuevas, cuales](const std::vector<bool>& reemplazar) {
        for (size_t i = 0; i < nuevas.size(); ++i) {
            const auto it = std::ranges::find(cuales, i);
            if (it == cuales.end() || reemplazar[size_t(it - cuales.begin())])
                m_archivos.encolar(nuevas[i]);
        }
    };
    if (repetidos.empty())
        seguir({});
    else
        m_ventana.mostrarDialogo(crearDialogoRepetidos(&m_ventana.window(), repetidos, nuevas.size() - repetidos.size(), seguir));
}

void ArchivosController::abrirArchivo(bool esLocal, const EntradaDto& archivo)
{
    const std::string r = ruta::unir(panel(esLocal).carpeta(), archivo.nombre);
    if (!esLocal)
        m_edicion.abrir(m_servidor, r, archivo);
    else
        m_abrir(r, [this](const std::string& error) {
            if (!error.empty())
                m_ventana.avisar(error);
        });
}

void ArchivosController::permisos(bool esLocal, const std::vector<EntradaDto>& entradas)
{
    SistemaArchivos* s = lado(esLocal);
    if (!s || entradas.empty())
        return;
    std::vector<std::string> rutas;
    for (const EntradaDto& e : entradas)
        rutas.push_back(ruta::unir(panel(esLocal).carpeta(), e.nombre));
    const std::string que = entradas.size() == 1 ? entradas.front().nombre : std::to_string(entradas.size()) + " elementos";
    m_ventana.mostrarDialogo(crearDialogoPermisos(
        &m_ventana.window(), que, entradas.front().modo, std::ranges::any_of(entradas, &EntradaDto::carpeta),
        [this, s, esLocal, rutas](uint32_t modo, bool dentro) {
            for (const std::string& r : rutas)
                s->cambiarPermisos(r, modo, dentro, alTerminar(esLocal));
        }));
}

void ArchivosController::pedirRuta(bool esLocal)
{
    if (!lado(esLocal))
        return;
    m_ventana.mostrarDialogo(crearDialogoTexto(&m_ventana.window(), "Ir a la carpeta", "Ruta", panel(esLocal).carpeta(), "Ir",
                                               [this, esLocal](const std::string& r) -> std::string {
                                                   if (!r.starts_with('/'))
                                                       return "Escribe la ruta completa, que empieza por «/».";
                                                   listar(esLocal, r);
                                                   return {};
                                               }));
}

void ArchivosController::eliminar(bool esLocal, const std::vector<std::string>& nombres)
{
    SistemaArchivos* s = lado(esLocal);
    if (!s || nombres.empty())
        return;
    // Las rutas se fijan ahora: la carpeta podría cambiar antes de responder.
    std::vector<std::string> rutas;
    for (const std::string& n : nombres)
        rutas.push_back(ruta::unir(panel(esLocal).carpeta(), n));
    const auto servidor = m_servidores.buscar(m_servidor);
    const std::string donde = esLocal ? "este equipo" : "«" + (servidor ? servidor->nombre() : "") + "»";
    m_ventana.preguntar(nombres.size() == 1 ? "¿Eliminar «" + nombres.front() + "»?"
                                            : "¿Eliminar " + std::to_string(nombres.size()) + " elementos?",
                        "Se borrará de " + donde + " y no se puede deshacer.", "Eliminar", [this, s, esLocal, rutas] {
                            for (const std::string& r : rutas)
                                s->eliminar(r, alTerminar(esLocal));
                        });
}

void ArchivosController::pedirNombre(bool esLocal, const std::string& actual)
{
    SistemaArchivos* s = lado(esLocal);
    if (!s)
        return;
    const bool nueva = actual.empty();
    m_ventana.mostrarDialogo(crearDialogoTexto(
        &m_ventana.window(), nueva ? "Nueva carpeta" : "Renombrar", "Nombre", actual, nueva ? "Crear" : "Renombrar",
        [this, s, esLocal, nueva, actual, carpeta = panel(esLocal).carpeta()](const std::string& nombre) {
            std::string error = validacion::nombreArchivo(nombre);
            if (!error.empty())
                return error;
            if (nueva)
                s->crearCarpeta(ruta::unir(carpeta, nombre), alTerminar(esLocal));
            else
                s->renombrar(ruta::unir(carpeta, actual), ruta::unir(carpeta, nombre), alTerminar(esLocal));
            return std::string();
        }));
}
