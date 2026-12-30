#pragma once

#include <string>

// La identidad de un servidor, como en known_hosts.
struct HuellaDto
{
    std::string host;
    int puerto = 22;
    std::string tipo;
    std::string huella;
    std::string fecha;
};
