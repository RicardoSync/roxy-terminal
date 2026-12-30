#include "view/glifos.h"

#include <string>

#include "ui/icon.h"

namespace {

void trazo(const char* nombre, const std::string& contenido)
{
    cutefish::ui::Icon::registerGlyph(
        nombre, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                "<g fill=\"none\" stroke=\"#000\" stroke-width=\"2\" stroke-linecap=\"round\" stroke-linejoin=\"round\">"
                    + contenido + "</g></svg>");
}

} // namespace

void registrarGlifos()
{
    trazo("tx-servidor", "<rect x=\"3.500\" y=\"4\" width=\"17\" height=\"7\" rx=\"2\"/><rect x=\"3.500\" y=\"13\" width=\"17\" height=\"7\" rx=\"2\"/><path d=\"M7.500 7.500h.01M7.500 16.500h.01\"/>");
    trazo("tx-terminal", "<path d=\"M5 7l5 5-5 5M12.500 18H19\"/>");
    trazo("tx-carpeta", "<path d=\"M3.500 18V6.500A1.500 1.500 0 0 1 5 5h4l2 2.500h8A1.500 1.500 0 0 1 20.500 9v9a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 18z\"/>");
    trazo("tx-archivo", "<path d=\"M13.500 3H7a2 2 0 0 0-2 2v14a2 2 0 0 0 2 2h10a2 2 0 0 0 2-2V8.500zM13.500 3v5.500H19\"/>");
    trazo("tx-llave", "<circle cx=\"8\" cy=\"15.500\" r=\"4\"/><path d=\"M11 12.500L19.500 4M16 7.500l3 3\"/>");
    trazo("tx-huella", "<path d=\"M12 3.500l7.500 3v5c0 4.500-3 7.500-7.500 9-4.500-1.500-7.500-4.500-7.500-9v-5zM8.800 12l2.300 2.300 4.200-4.500\"/>");
    trazo("tx-ajustes", "<path d=\"M4 7h9M17 7h3M4 17h3M11 17h9\"/><circle cx=\"15\" cy=\"7\" r=\"2\"/><circle cx=\"9\" cy=\"17\" r=\"2\"/>");
    trazo("tx-mas", "<path d=\"M12 5v14M5 12h14\"/>");
    trazo("tx-menu", "<path d=\"M5.500 12h.01M12 12h.01M18.500 12h.01\"/>");
    trazo("tx-subir-nivel", "<path d=\"M12 19V6M6 11.500L12 5.500l6 6\"/>");
    trazo("tx-actualizar", "<path d=\"M19 12a7 7 0 1 1-2.200-5.100M19 4v4h-4\"/>");
    trazo("tx-carpeta-nueva", "<path d=\"M3.500 18V6.500A1.500 1.500 0 0 1 5 5h4l2 2.500h8A1.500 1.500 0 0 1 20.500 9v9a1.500 1.500 0 0 1-1.500 1.500H5A1.500 1.500 0 0 1 3.500 18zM12 11v5M9.500 13.500h5\"/>");
    trazo("tx-copiar", "<rect x=\"8.500\" y=\"8.500\" width=\"11\" height=\"11\" rx=\"2\"/><path d=\"M15.500 5.500a1.500 1.500 0 0 0-1.500-1.500H6A2 2 0 0 0 4 6v8a1.500 1.500 0 0 0 1.500 1.500\"/>");
    trazo("tx-eliminar", "<path d=\"M4.500 7h15M9 7V4.500h6V7M6.500 7l1 13h9l1-13\"/>");
    trazo("tx-cerrar", "<path d=\"M7 7l10 10M17 7L7 17\"/>");
    trazo("tx-aviso", "<path d=\"M12 4L3 19.500h18zM12 10.500v4M12 17h.01\"/>");
    trazo("tx-buscar", "<circle cx=\"10.500\" cy=\"10.500\" r=\"6\"/><path d=\"M15 15l5 5\"/>");
    trazo("tx-ocultos", "<path d=\"M2.500 12C5 7.500 8.300 5.500 12 5.500s7 2 9.500 6.500c-2.500 4.500-5.800 6.500-9.500 6.500S5 16.500 2.500 12z\"/><circle cx=\"12\" cy=\"12\" r=\"2.800\"/>");
    trazo("tx-comando", "<path d=\"M13 3L5 13.500h6L10.500 21 19 10.500h-6z\"/>");
    trazo("tx-subida", "<path d=\"M12 19V6M6.500 11L12 5.500 17.500 11\"/>");
    trazo("tx-bajada", "<path d=\"M12 5v13M6.500 13l5.500 5.500 5.500-5.500\"/>");
}
