#include "service/abridor.h"

#include <algorithm>
#include <fstream>
#include <memory>
#include <vector>

#include "base/application_registry.h"
#include "base/desktop_entry.h"
#include "base/mime_apps.h"
#include "base/mime_database.h"
#include "base/process.h"
#include "base/url.h"
#include "util/texto.h"

using namespace cutefish;

namespace {

// Las aplicaciones instaladas se leen en un hilo: antes de que acabe, no hay
// ninguna.
void conAplicaciones(std::function<void(base::ApplicationRegistry&)> sigue)
{
    base::ApplicationRegistry& registro = base::ApplicationRegistry::instance();
    if (!registro.isLoading()) {
        sigue(registro);
        return;
    }
    auto espera = std::make_shared<base::Subscription>();
    *espera = registro.changed.connect([&registro, espera, sigue = std::move(sigue)] {
        if (registro.isLoading())
            return;
        const auto seguir = sigue;
        const auto ultima = espera;
        ultima->reset();
        seguir(registro);
    });
}

std::shared_ptr<const base::DesktopEntry> editorDeTexto(const base::ApplicationRegistry& registro)
{
    const std::vector<std::string> listas = base::mimeapps::listPaths();
    std::vector<std::string> candidatas = base::mimeapps::applications("text/plain", listas);
    candidatas.insert(candidatas.begin(), base::mimeapps::defaultApplication(listas, "text/plain"));
    for (const std::string& c : candidatas) {
        if (c.empty())
            continue;
        auto e = registro.byPath(c);
        if (!e)
            e = registro.installedById(c);
        if (e && !e->terminal && !e->exec.empty())
            return e;
    }
    return {};
}

bool abrirConEditor(const base::ApplicationRegistry& registro, const std::string& r)
{
    const auto editor = editorDeTexto(registro);
    if (!editor)
        return false;
    const std::vector<std::string> orden = editor->commandForArguments({r});
    return !orden.empty()
        && base::Process::startDetached(orden.front(), {orden.begin() + 1, orden.end()}, editor->workingDirectory) > 0;
}

} // namespace

bool pareceTexto(const std::string& ruta)
{
    const std::string tipo = base::mime::typeForFile(ruta);
    if (tipo.starts_with("image/") && tipo != "image/svg+xml")
        return false;
    if (tipo == "application/pdf" || tipo.starts_with("audio/") || tipo.starts_with("video/"))
        return false;
    std::ifstream f(ruta, std::ios::binary);
    char b[8192];
    f.read(b, sizeof b);
    return std::none_of(b, b + f.gcount(), [](char c) {
        const auto u = static_cast<unsigned char>(c);
        return u < 32 && u != '\t' && u != '\n' && u != '\r' && u != '\f' && u != 27;
    });
}

void abrirArchivo(const std::string& r, std::function<void(const std::string&)> fin)
{
    if (!std::ifstream(r)) {
        fin("No se pudo leer «" + ruta::nombre(r) + "» en este equipo.");
        return;
    }
    conAplicaciones([r, fin = std::move(fin)](base::ApplicationRegistry& registro) {
        if (pareceTexto(r) && abrirConEditor(registro, r)) {
            fin({});
            return;
        }
        base::mimeapps::openUri(base::url::fromLocalFile(r), {}, [fin, r](bool si) {
            fin(si ? "" : "No hay ninguna aplicación para abrir «" + ruta::nombre(r) + "».");
        });
    });
}
