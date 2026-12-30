#pragma once

#include "service/emulador.h"
#include "service/ssh_service.h"

// Lo común a las sesiones: la terminal. Las demás ponen de dónde vienen los
// bytes y a dónde van.
class SesionBase : public Sesion
{
public:
    SesionBase();
    void escribir(const std::string& bytes) override;
    void tecla(const TeclaDto& tecla) override;
    void pegar(const std::string& texto) override;
    void rueda(int lineas, int columna, int fila) override;
    void raton(int boton, bool pulsado, int columna, int fila) override;
    void desplazar(int lineas) override;
    void redimensionar(int columnas, int filas) override;
    std::string leer(PosicionDto desde, PosicionDto hasta) const override { return m_emulador.leer(desde, hasta); }

protected:
    virtual void enviar(const std::string& bytes) = 0;
    void estado(FaseSesion fase, const std::string& mensaje);
    void avisar();
    // Terminal nueva y encendida, al entrar; apagada no tiene cursor.
    void reiniciar();
    void apagar();

    Emulador m_emulador;

private:
    bool m_encendida = false;
};
