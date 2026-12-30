#pragma once

// Las teclas que no son texto: lo que se envía depende del modo de la terminal.
enum class Tecla {
    Intro, Tabulador, Retroceso, Escape, Arriba, Abajo, Izquierda, Derecha, Insertar, Suprimir, Inicio, Fin,
    RePag, AvPag, Funcion
};

struct TeclaDto
{
    Tecla tecla = Tecla::Intro;
    int numero = 0; // el de la tecla de función
    bool mayus = false;
    bool alt = false;
    bool ctrl = false;
};
