#pragma once

#include <functional>

#include "ui/layout.h"

// Lo primero que se ve, mientras no hay servidores: qué es la aplicación y por
// dónde empezar.
class Bienvenida : public cutefish::ui::Column
{
public:
    Bienvenida();
    std::function<void()> alEmpezar;
};
