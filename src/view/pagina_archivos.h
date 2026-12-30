#pragma once

#include <array>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "base/timer.h"
#include "dto/archivo.h"
#include "dto/servidor.h"
#include "ui/combo_box.h"
#include "ui/list_view.h"
#include "ui/menu.h"
#include "ui/search_field.h"
#include "util/medidor.h"
#include "view/componentes.h"

// Un lado del gestor: la carpeta abierta y lo que tiene dentro.
class PanelArchivos : public cutefish::ui::Column
{
public:
    // `accion` es lo que hace su botón: «Subir» o «Descargar».
    PanelArchivos(const std::string& nombre, const std::string& accion);
    void setCarpeta(const std::string& carpeta, const ListadoDto& listado);
    const std::string& carpeta() const { return m_carpeta; }
    // Todo lo que hay, aunque no se vea.
    const std::vector<EntradaDto>& entradas() const { return m_todas; }
    enum class Orden { Nombre, Tamano, Fecha };
    void ordenar(Orden orden, bool alReves);
    void setOcultos(bool mostrar);
    // Solo se ve lo que contiene ese texto en el nombre.
    void abrirBuscador();
    void cerrarBuscador();
    std::vector<std::string> seleccion() const { return {m_elegidas.begin(), m_elegidas.end()}; }
    // Sin nada que mostrar: solo el texto. Con `reintentar` se puede actualizar.
    void setAviso(const std::string& aviso, bool reintentar = false);
    // Para poner el título o la lista de servidores.
    cutefish::ui::Row& encabezado() { return *m_encabezado; }

    std::function<void(const std::string& ruta)> alAbrir;
    std::function<void(const EntradaDto& archivo)> alAbrirArchivo;
    std::function<void(const std::vector<EntradaDto>& entradas)> alPermisos;
    // Mostrar o no los ocultos.
    std::function<void()> alOcultos;
    std::function<void(const std::vector<std::string>& nombres)> alTransferir;
    std::function<void()> alCrearCarpeta;
    std::function<void(const std::string& nombre)> alRenombrar;
    std::function<void(const std::vector<std::string>& nombres)> alEliminar;
    // Soltaron aquí lo elegido en el otro panel.
    std::function<void()> alRecibir;
    // Soltaron archivos de otra aplicación; si no se pone, no se admiten.
    std::function<void(const std::vector<std::string>& rutas)> alSoltar;
    // Escribir a qué carpeta ir.
    std::function<void()> alIr;

private:
    class Fila;
    class Zona;
    class Ruta;
    class Marco;
    class Titulo;
    class Buscador;
    void pulsar(size_t fila, const cutefish::ui::PointerEvent& evento);
    void soltar(size_t fila, const cutefish::ui::PointerEvent& evento);
    void menu(cutefish::ui::PointF donde);
    void refrescar();
    // Vuelve a filtrar y ordenar.
    void mostrar();
    void abrir(const EntradaDto& entrada);
    std::vector<EntradaDto> elegidas() const;
    bool tecla(const cutefish::ui::KeyEvent& evento);
    // Elige de `ancla` a `fila`, además de `antes`.
    void elegirTramo(size_t ancla, size_t fila, std::set<std::string> antes = {});
    void elegirTodo();

    std::string m_accion;
    std::string m_carpeta;
    std::vector<EntradaDto> m_todas;
    std::vector<EntradaDto> m_entradas; // las que se ven
    size_t m_ocultas = 0;
    Orden m_orden = Orden::Nombre;
    bool m_alReves = false;
    bool m_mostrarOcultos = false;
    std::string m_mensaje; // el aviso puesto desde fuera o el error de la carpeta
    std::set<std::string> m_elegidas;
    size_t m_ancla = 0;  // desde dónde extiende Mayús
    size_t m_actual = 0; // la última fila pulsada o alcanzada con el teclado
    Zona* m_zona;
    cutefish::ui::Row* m_encabezado;
    cutefish::ui::Label* m_ruta;
    componentes::BotonIcono* m_arriba;
    componentes::BotonIcono* m_buscar;
    componentes::BotonIcono* m_verOcultos;
    componentes::BotonIcono* m_nueva;
    componentes::BotonIcono* m_recargar;
    Buscador* m_filaBuscador;
    cutefish::ui::SearchField* m_buscador;
    std::array<Titulo*, 3> m_titulos;
    cutefish::ui::ListView* m_lista;
    cutefish::ui::Column* m_hueco;
    cutefish::ui::Label* m_aviso;
    cutefish::ui::Label* m_cuenta;
    cutefish::ui::DialogButton* m_boton;
    cutefish::ui::Menu m_menu;
};

class PaginaArchivos : public cutefish::ui::Column
{
public:
    PaginaArchivos();
    PanelArchivos& local() { return *m_local; }
    PanelArchivos& remoto() { return *m_remoto; }
    void setServidores(const std::vector<ServidorDto>& servidores, int64_t elegido);
    void setTransferencias(const std::vector<TransferenciaDto>& transferencias);
    void setOcultos(bool mostrar);

    std::function<void(int64_t id)> alElegirServidor;
    std::function<void(int64_t id)> alCancelar;
    std::function<void(int64_t id)> alReintentar;
    std::function<void()> alLimpiar;

private:
    class FilaCola;
    PanelArchivos* m_local;
    PanelArchivos* m_remoto;
    cutefish::ui::ComboBox* m_servidor;
    std::vector<int64_t> m_ids;
    cutefish::ui::Column* m_cola;
    cutefish::ui::Column* m_filas;
    void resumir();
    cutefish::ui::Label* m_resumen;
    std::map<int64_t, FilaCola*> m_porId;
    std::vector<TransferenciaDto> m_transferencias;
    cutefish::base::Timer m_reloj; // la velocidad cambia aunque no lleguen avances
};
