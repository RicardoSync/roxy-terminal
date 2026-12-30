#pragma once

#include <chrono>
#include <cstdint>
#include <deque>
#include <utility>

// La velocidad de una copia en los últimos segundos.
class Medidor
{
public:
    using Reloj = std::chrono::steady_clock;

    void anotar(uint64_t hechos, Reloj::time_point ahora = Reloj::now())
    {
        if (!m_muestras.empty() && hechos < m_muestras.back().second)
            m_muestras.clear(); // empezó otra vez
        if (m_muestras.empty() || hechos > m_muestras.back().second)
            m_muestras.emplace_back(ahora, hechos);
        while (m_muestras.size() > 2 && ahora - m_muestras[1].first > kVentana)
            m_muestras.pop_front();
    }
    // Bytes por segundo; 0 si aún no se sabe o lleva un rato parada.
    double velocidad(Reloj::time_point ahora = Reloj::now()) const
    {
        if (m_muestras.size() < 2 || ahora - m_muestras.back().first > kVentana)
            return 0;
        const std::chrono::duration<double> pasado = ahora - m_muestras.front().first;
        return pasado.count() < 0.5 ? 0 : double(m_muestras.back().second - m_muestras.front().second) / pasado.count();
    }

private:
    static constexpr std::chrono::seconds kVentana {4};
    std::deque<std::pair<Reloj::time_point, uint64_t>> m_muestras;
};
