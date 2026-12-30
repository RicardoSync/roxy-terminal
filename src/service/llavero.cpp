#include "service/llavero.h"

#include <map>
#include <tuple>
#include <vector>

#include "base/dbus.h"
#include "util/texto.h"
#include "version.h"

using namespace cutefish::base;
using dbus::ObjectPath;
using dbus::Variant;

namespace {

constexpr const char* kServicio = "org.freedesktop.secrets";
constexpr const char* kRaiz = "/org/freedesktop/secrets";
constexpr const char* kColeccion = "/org/freedesktop/secrets/aliases/default";
constexpr const char* kSinLlavero = "No se pudo usar el llavero del sistema.";

using Rutas = std::vector<ObjectPath>;
using Atributos = std::map<std::string, std::string>;
// Sesión, parámetros, valor y tipo.
using Secreto = std::tuple<ObjectPath, std::vector<uint8_t>, std::vector<uint8_t>, std::string>;

} // namespace

struct Llavero::Datos
{
    Atributos atributos;
    dbus::Connection* bus = nullptr;
    ObjectPath sesion;
    dbus::PendingCall llamada;
    dbus::Match aviso;
    std::function<void(Respuesta)> alLlegar;

    dbus::Proxy servicio() const { return {bus, kServicio, kRaiz, "org.freedesktop.Secret.Service"}; }

    void responder(Respuesta r)
    {
        luego([this, r = std::move(r)] {
            aviso.reset();
            if (const auto f = std::exchange(alLlegar, {}))
                f(r);
        });
    }

    // Abre lo que haga falta y sigue; el sistema puede tener que preguntar.
    void abrir(const Rutas& que, std::function<void()> sigue)
    {
        Rutas abiertos;
        ObjectPath pregunta;
        if (!servicio().call("Unlock", que).read(abiertos, pregunta))
            return responder({kSinLlavero, {}});
        if (pregunta.path == "/")
            return sigue();
        const dbus::Proxy p(bus, kServicio, pregunta.path, "org.freedesktop.Secret.Prompt");
        aviso = p.onSignal("Completed", [this, sigue = std::move(sigue)](const dbus::Message& m) {
            const auto cancelada = m.argument<bool>(0);
            if (cancelada && !*cancelada)
                luego(sigue);
            else
                responder({"El llavero del sistema sigue cerrado.", {}});
        });
        if (p.call("Prompt", std::string()).isError())
            responder({kSinLlavero, {}});
    }

    std::pair<Rutas, Rutas> buscar() const
    {
        std::pair<Rutas, Rutas> r;
        servicio().call("SearchItems", atributos).read(r.first, r.second);
        return r;
    }
};

Llavero::Llavero(std::string atributo)
    : m_d(std::make_unique<Datos>())
{
    // El nombre de antes: cambiarlo perdería la clave de los datos ya guardados.
    m_d->atributos = {{"xdg:schema", "org.cutefish.termix"}, {"clave", std::move(atributo)}};
}

Llavero::~Llavero() = default;

void Llavero::leer(std::function<void(Respuesta)> alLlegar)
{
    Datos& d = *m_d;
    d.alLlegar = std::move(alLlegar);
    d.bus = dbus::Connection::session();
    Variant nada;
    if (!d.bus || !d.servicio().call("OpenSession", std::string("plain"), Variant(std::string())).read(nada, d.sesion))
        return d.responder({kSinLlavero, {}});
    // La colección también: hará falta abierta para guardar.
    d.abrir({{kColeccion}}, [&d] {
        Rutas abiertos, cerrados;
        if (!d.servicio().call("SearchItems", d.atributos).read(abiertos, cerrados))
            return d.responder({kSinLlavero, {}});
        if (abiertos.empty() && cerrados.empty())
            return d.responder({});
        const ObjectPath cual = abiertos.empty() ? cerrados.front() : abiertos.front();
        d.abrir({cual}, [&d, cual] {
            const dbus::Proxy p(d.bus, kServicio, cual.path, "org.freedesktop.Secret.Item");
            Secreto s;
            if (!p.call("GetSecret", d.sesion).read(s))
                return d.responder({kSinLlavero, {}});
            const auto& v = std::get<2>(s);
            d.responder({{}, std::string(v.begin(), v.end())});
        });
    });
}

std::string Llavero::guardar(const std::string& clave)
{
    Datos& d = *m_d;
    const dbus::VariantMap propiedades {
        {"org.freedesktop.Secret.Item.Label", std::string("Datos de ") + version::kNombre},
        {"org.freedesktop.Secret.Item.Attributes", d.atributos},
    };
    const Secreto s {d.sesion, {}, {clave.begin(), clave.end()}, "text/plain"};
    const dbus::Proxy p(d.bus, kServicio, kColeccion, "org.freedesktop.Secret.Collection");
    ObjectPath creado, pregunta;
    if (!p.call("CreateItem", propiedades, s, true).read(creado, pregunta) || creado.path == "/")
        return "No se pudo guardar la clave en el llavero del sistema.";
    return {};
}

void Llavero::eliminar()
{
    const auto [abiertos, cerrados] = m_d->buscar();
    for (const ObjectPath& o : abiertos)
        dbus::Proxy(m_d->bus, kServicio, o.path, "org.freedesktop.Secret.Item").call("Delete");
}
