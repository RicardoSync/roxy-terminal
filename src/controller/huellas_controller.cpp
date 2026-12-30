#include "controller/huellas_controller.h"

HuellasController::HuellasController(Ventana& ventana, HuellaDao& huellas)
    : m_ventana(ventana)
    , m_huellas(huellas)
{
    ventana.huellas().alEliminar = [this](const HuellaDto& h) {
        m_ventana.preguntar("¿Olvidar «" + h.host + "»?", "La próxima vez que te conectes se te pedirá confirmar su identidad.",
                            "Olvidar", [this, h] {
                                m_ventana.intentar([&] { m_huellas.eliminar(h.host, h.puerto); });
                                refrescar();
                            });
    };
    refrescar();
}

void HuellasController::refrescar() { m_ventana.huellas().setHuellas(m_huellas.listar()); }

void HuellasController::comprobar(const HuellaDto& h, std::function<void(bool)> responder)
{
    const auto conocida = m_huellas.buscar(h.host, h.puerto);
    if (conocida && conocida->tipo == h.tipo && conocida->huella == h.huella) {
        responder(true);
        return;
    }
    const auto confiar = [this, h, responder] {
        m_ventana.intentar([&] { m_huellas.guardar(h); });
        refrescar();
        responder(true);
    };
    const auto rechazar = [responder] { responder(false); };
    if (conocida)
        m_ventana.preguntar("La identidad de «" + h.host + "» cambió",
                            "Alguien podría estar suplantando al servidor, o quizá se reinstaló. Continúa solo si "
                            "sabes a qué se debe.\n\nAntes: " + conocida->huella + "\nAhora: " + h.huella,
                            "Confiar igualmente", confiar, true, rechazar);
    else
        m_ventana.preguntar("¿Confiar en «" + h.host + "»?",
                            "Es la primera vez que te conectas. Comprueba que esta huella " + h.tipo
                                + " sea la del servidor:\n\n" + h.huella,
                            "Confiar", confiar, false, rechazar);
}
