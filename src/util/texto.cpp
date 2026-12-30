#include "util/texto.h"

#include <cstdio>
#include <cstring>
#include <ctime>

#include "base/event_loop.h"

namespace {

const char* const kMeses[] = {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"};

std::tm local(int64_t cuando)
{
    const std::time_t t = cuando;
    std::tm r {};
    localtime_r(&t, &r);
    return r;
}

std::u32string plano(const std::string& s)
{
    static const std::u32string con = U"áéíóúüñÁÉÍÓÚÜÑ";
    static const std::u32string sin = U"aeiouunaeiouun";
    std::u32string r = texto::aUtf32(s);
    for (char32_t& c : r) {
        if (c >= U'A' && c <= U'Z')
            c += 32;
        else if (const size_t i = con.find(c); i != std::u32string::npos)
            c = sin[i];
    }
    return r;
}

} // namespace

namespace texto {

std::string recortar(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool contiene(const std::string& donde, const std::string& que)
{
    return plano(donde).find(plano(que)) != std::u32string::npos;
}

std::string tamano(uint64_t bytes)
{
    const char* const unidades[] = {"B", "KB", "MB", "GB", "TB"};
    double v = double(bytes);
    int i = 0;
    while (v >= 1000 && i < 4) {
        v /= 1000;
        ++i;
    }
    char b[32];
    std::snprintf(b, sizeof b, i == 0 || v >= 100 ? "%.0f %s" : "%.1f %s", v, unidades[i]);
    return b;
}

std::string duracion(double segundos)
{
    const int64_t s = int64_t(segundos + 0.999);
    if (s < 60)
        return std::to_string(s) + " s";
    if (s < 600)
        return std::to_string(s / 60) + " min" + (s % 60 ? " " + std::to_string(s % 60) + " s" : "");
    if (s < 3600)
        return std::to_string((s + 59) / 60) + " min";
    if (s < 100 * 3600)
        return std::to_string(s / 3600) + " h" + (s % 3600 / 60 ? " " + std::to_string(s % 3600 / 60) + " min" : "");
    return "más de 4 días";
}

std::string fecha(int64_t cuando)
{
    const std::tm t = local(cuando);
    return std::to_string(t.tm_mday) + " " + kMeses[t.tm_mon] + " " + std::to_string(t.tm_year + 1900);
}

std::string cuando(int64_t cuando)
{
    const int64_t ahora = std::time(nullptr);
    std::tm ayer = local(ahora);
    --ayer.tm_mday;
    ayer.tm_isdst = -1;
    const std::string dia = fecha(cuando);
    const std::string cerca = dia == fecha(ahora) ? "Hoy" : dia == fecha(std::mktime(&ayer)) ? "Ayer" : "";
    if (cerca.empty())
        return dia;
    const std::tm t = local(cuando);
    char b[16];
    std::snprintf(b, sizeof b, ", %02d:%02d", t.tm_hour, t.tm_min);
    return cerca + b;
}

std::string hoy() { return fecha(std::time(nullptr)); }

std::string permisos(uint32_t modo)
{
    std::string r = "rwxrwxrwx";
    for (int i = 0; i < 9; ++i) {
        if (!(modo & (0400u >> i)))
            r[size_t(i)] = '-';
    }
    return r;
}

void olvidar(std::string& s)
{
    explicit_bzero(s.data(), s.size());
    s.clear();
}

std::u32string aUtf32(const std::string& s)
{
    std::u32string r;
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n == 0 || i + n > s.size()) {
            r += U'\uFFFD';
            ++i;
            continue;
        }
        char32_t v = n == 1 ? c : c & (0x7F >> n);
        for (int k = 1; k < n; ++k)
            v = v << 6 | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        r += v;
        i += n;
    }
    return r;
}

std::string aUtf8(char32_t c)
{
    if (c < 0x80)
        return {char(c)};
    if (c < 0x800)
        return {char(0xC0 | c >> 6), char(0x80 | (c & 0x3F))};
    if (c < 0x10000)
        return {char(0xE0 | c >> 12), char(0x80 | (c >> 6 & 0x3F)), char(0x80 | (c & 0x3F))};
    return {char(0xF0 | c >> 18), char(0x80 | (c >> 12 & 0x3F)), char(0x80 | (c >> 6 & 0x3F)), char(0x80 | (c & 0x3F))};
}

} // namespace texto

namespace ruta {

std::string unir(const std::string& carpeta, const std::string& nombre)
{
    return carpeta.ends_with('/') ? carpeta + nombre : carpeta + "/" + nombre;
}

std::string padre(const std::string& r)
{
    const size_t i = r.rfind('/');
    return i == 0 || i == std::string::npos ? "/" : r.substr(0, i);
}

std::string nombre(const std::string& r) { return r.substr(r.rfind('/') + 1); }

} // namespace ruta

void luego(std::function<void()> tarea) { cutefish::base::EventLoop::current()->post(std::move(tarea)); }
