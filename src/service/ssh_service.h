#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "dto/huella.h"
#include "dto/pantalla.h"
#include "dto/servidor.h"
#include "dto/sesion.h"
#include "dto/tecla.h"

// Una terminal remota. Todo se llama y avisa en el hilo de la interfaz.
class Sesion
{
public:
    virtual ~Sesion() = default;
    // También sirve para volver a conectar.
    virtual void conectar() = 0;
    // Texto tecleado, tal cual.
    virtual void escribir(const std::string& bytes) = 0;
    virtual void tecla(const TeclaDto& tecla) = 0;
    virtual void pegar(const std::string& texto) = 0;
    // La rueda, positiva hacia abajo, sobre una celda. Según lo que corra,
    // mueve el historial o va al programa.
    virtual void rueda(int lineas, int columna, int fila) = 0;
    // Para los programas que usan el ratón. Botón: 1 izquierdo, 2 central,
    // 3 derecho; 0, solo se movió.
    virtual void raton(int boton, bool pulsado, int columna, int fila) = 0;
    // Mueve lo que se ve por el historial; positivo hacia abajo.
    virtual void desplazar(int lineas) = 0;
    virtual std::string leer(PosicionDto desde, PosicionDto hasta) const = 0;
    virtual void redimensionar(int columnas, int filas) = 0;

    std::function<void(const EstadoSesionDto&)> alCambiarEstado;
    std::function<void(const PantallaDto&)> alCambiarPantalla;
    // La identidad que presenta el servidor; no sigue hasta que se responde.
    std::function<void(const HuellaDto&, std::function<void(bool aceptar)> responder)> alPedirHuella;
    // Una contraseña o frase que falta; sin valor si se cancela.
    std::function<void(const std::string& pregunta, std::function<void(std::optional<std::string>)> responder)>
        alPedirSecreto;
};

class SshService
{
public:
    virtual ~SshService() = default;
    virtual std::unique_ptr<Sesion> crear(const ServidorDto& servidor) = 0;
};
