#pragma once

#include <functional>
#include <string>

#include "dao/base_datos.h"
#include "ui/file_chooser.h"
#include "view/ventana.h"

// La copia de seguridad cifrada: exportar todo y volver a traerlo.
class CopiaController
{
public:
    // Sin base (la demostración) no hay nada que copiar.
    CopiaController(Ventana& ventana, BaseDatos* base);
    // Se importó algo: hay que volver a leerlo todo.
    std::function<void()> alCambiar;

private:
    void exportar(std::string archivo);
    void importar(const std::string& archivo);

    Ventana& m_ventana;
    BaseDatos* m_base;
    cutefish::ui::FileChooser m_guardar;
    cutefish::ui::FileChooser m_abrir;
};
