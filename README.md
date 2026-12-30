<p align="center">
  <img src="recursos/png/roxy-256.png" width="128" alt="Logotipo de Roxy Terminal">
</p>

<h1 align="center">Roxy Terminal</h1>

<p align="center">
  Conéctate a tus servidores por SSH, mueve y edita sus archivos, y guarda llaves y
  contraseñas cifradas. Todo en un solo lugar, para el escritorio Cutefish.
</p>

![Lista de servidores](docs/capturas/servidores.png)

## Qué hace

- **Terminal:** varias sesiones SSH en pestañas y comandos guardados.
- **Archivos:** dos paneles por SFTP, con velocidad y tiempo restante, búsqueda,
  orden por columna, archivos ocultos, permisos y edición de archivos remotos.
- **Llaves:** crea llaves y las instala en el servidor para entrar sin contraseña.
- **Seguridad:** datos cifrados y aviso si cambia la huella de un servidor.
- **Copia de seguridad** para llevar los datos a otro equipo.

| Terminal | Archivos |
|----------|----------|
| ![Sesión SSH](docs/capturas/terminal.png) | ![Archivos por SFTP](docs/capturas/archivos.png) |

## Instalar

Es un paquete para Debian 13 (amd64) con Cutefish. `cutefish-toolkit` tiene que estar
disponible en los repositorios del equipo.

Descarga el `.deb` de la página de *Releases* y, en la carpeta donde quedó:

```sh
sudo apt install ./roxy-terminal_0.1.1_amd64.deb
```

Pendiente: grupos de servidores, túneles e importar `~/.ssh/config`.

## Dónde se guarda

Todo está en `~/.local/share/roxy-terminal/datos.db`, cifrado con SQLCipher (AES-256 y
HMAC-SHA512). La clave es aleatoria y vive en el llavero del sistema
(`org.freedesktop.secrets`): sin ella el archivo no se puede abrir. Para llevarlo
a otro equipo, Ajustes → Copia de seguridad.

La aplicación se llamaba Termix: al arrancar se trae la carpeta de entonces, y la
clave conserva en el llavero su nombre anterior.

## Compilar

Necesita `cutefish-toolkit`, CMake, pkg-config, un compilador de C++20 y
`libssh-dev`, `libvterm-dev` y `libsqlcipher-dev`.

```sh
cmake -S . -B build
cmake --build build -j
./build/roxy-terminal     # con --demo, servidores de ejemplo y sin red
                          # con --datos CARPETA, los datos de otra carpeta
ctest --test-dir build -j15    # deja capturas en build/capturas
(cd build && cpack -G DEB)    # el paquete .deb
```

## Estructura

`view → controller → service / dao`, con los DTO entre capas.

| Carpeta      | Qué hay                                                        |
|--------------|----------------------------------------------------------------|
| `dto`        | Datos simples                                                  |
| `dao`        | Interfaces de guardado, sobre la base cifrada (`sqlite_dao`) o en memoria (`memoria_dao`) |
| `service`    | Interfaces de SSH, SFTP y llaves, con versiones `*_real` y `*_demo` |
| `controller` | Decisiones                                                     |
| `view`       | Lo que se ve; no conoce DAO ni servicios                       |

El logotipo y sus variantes están en `recursos`; los tamaños pequeños tienen su propio
dibujo. En la aplicación va siempre el icono claro, también sobre fondo oscuro.

`src/main.cpp` elige qué versión se usa de cada interfaz. El nombre, la versión y
los datos de «Acerca de» están en `src/version.cpp`; el nombre y el número los
pone `CMakeLists.txt`.

Cada conexión tiene su hilo (`ssh_real`), que solo mueve bytes; la terminal
(`emulador`) se interpreta en el hilo de la interfaz. Las pruebas `ssh-*` se
conectan a un servidor propio que solo escucha en 127.0.0.1; `ssh-sftp`,
`ssh-copias` y `ssh-edicion` necesitan además el `sftp-server` de OpenSSH (paquete
`openssh-sftp-server`, o su ruta en `ROXY_SFTP_SERVER`) y sin él se saltan.

SFTP (`archivos_real` y `cliente_sftp`) usa una conexión por servidor. Las
operaciones cortas se cuelan entre los trozos de una copia; antes hay que recoger
lo que esté en camino, porque libssh no encuentra después esas respuestas.
Cada archivo se copia con un nombre provisional y solo al acabar toma el suyo.

Un archivo del servidor se edita con el programa de este equipo
(`edicion_controller`): se baja a una carpeta privada de `/tmp`, se sube cada vez
que se guarda y la copia se borra al salir. Si entretanto cambió en el servidor,
se pregunta antes de reemplazarlo.

## Atajos

| Atajo                    | Acción                    |
|--------------------------|---------------------------|
| Ctrl+Mayús+N             | Nuevo servidor            |
| Ctrl+Mayús+W             | Cerrar la sesión          |
| Ctrl+AvPág / Ctrl+RePág  | Cambiar de pestaña        |
| Ctrl+Mayús+C / V         | Copiar y pegar            |
| Ctrl+A, Escape           | Archivos: elegir todo o nada |
| Mayús+flechas            | Archivos: extender lo elegido |
| F2, F5, Supr, Retroceso  | Archivos: renombrar, actualizar, eliminar, subir de carpeta |
| Intro o doble clic       | Archivos: abrir la carpeta, o editar el archivo |
| Ctrl+F, Ctrl+H           | Archivos: buscar, y ver los ocultos |
| Ctrl+Mayús+P             | Terminal: comandos guardados |
| Mayús+RePág / AvPág      | Moverse por el historial  |
| Mayús+Inicio / Fin       | Principio y final         |

## Autor

Ricardo Escobedo ([@RicardoSync](https://github.com/RicardoSync))

## Licencia

© 2026 Ricardo Escobedo. Software libre bajo la [GPL-3.0](LICENSE): puedes usarlo,
modificarlo y compartirlo; si distribuyes una versión modificada, tiene que llevar la
misma licencia y ofrecer su código.
