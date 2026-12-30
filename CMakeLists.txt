cmake_minimum_required(VERSION 3.25)
project(roxy-terminal VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # para el editor
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Lo que ve el usuario se cambia solo aquí.
set(APP_NOMBRE "Roxy Terminal")

find_package(CutefishToolkit REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(TERMINAL REQUIRED IMPORTED_TARGET libssh vterm)
pkg_check_modules(SQLCIPHER REQUIRED IMPORTED_TARGET sqlcipher)
include(GNUInstallDirs)

add_library(nucleo STATIC
  src/controller/ajustes_controller.cpp
  src/controller/aplicacion_controller.cpp
  src/controller/archivos_controller.cpp
  src/controller/comandos_controller.cpp
  src/controller/copia_controller.cpp
  src/controller/edicion_controller.cpp
  src/controller/huellas_controller.cpp
  src/controller/llaves_controller.cpp
  src/controller/servidores_controller.cpp
  src/controller/sesiones_controller.cpp
  src/dao/base_datos.cpp
  src/dao/memoria_dao.cpp
  src/dao/sqlite_dao.cpp
  src/service/abridor.cpp
  src/service/archivos_demo.cpp
  src/service/archivos_real.cpp
  src/service/cliente_sftp.cpp
  src/service/conexion_ssh.cpp
  src/service/emulador.cpp
  src/service/llave_demo.cpp
  src/service/llave_real.cpp
  src/service/llavero.cpp
  src/service/sesion_base.cpp
  src/service/ssh_demo.cpp
  src/service/ssh_real.cpp
  src/service/validacion.cpp
  src/util/texto.cpp
  src/version.cpp
  src/view/acerca.cpp
  src/view/bienvenida.cpp
  src/view/componentes.cpp
  src/view/dialogo_clave.cpp
  src/view/dialogo_comando.cpp
  src/view/dialogo_llave.cpp
  src/view/dialogo_permisos.cpp
  src/view/dialogo_repetidos.cpp
  src/view/dialogo_servidor.cpp
  src/view/dialogo_texto.cpp
  src/view/glifos.cpp
  src/view/pagina_ajustes.cpp
  src/view/pagina_archivos.cpp
  src/view/pagina_comandos.cpp
  src/view/pagina_huellas.cpp
  src/view/pagina_llaves.cpp
  src/view/pagina_servidores.cpp
  src/view/pagina_terminales.cpp
  src/view/ventana.cpp
  src/view/vista_terminal.cpp)
target_include_directories(nucleo PUBLIC src)
target_link_libraries(nucleo PUBLIC Cutefish::Toolkit PRIVATE PkgConfig::TERMINAL PkgConfig::SQLCIPHER Threads::Threads)
# Solo version.cpp: el resto pregunta ahí.
set_source_files_properties(src/version.cpp PROPERTIES COMPILE_DEFINITIONS
  "APP_NOMBRE=\"${APP_NOMBRE}\";APP_VERSION=\"${PROJECT_VERSION}\"")
target_compile_options(nucleo PRIVATE -Wall -Wextra -Wno-missing-field-initializers)

add_executable(roxy-terminal src/main.cpp)
target_link_libraries(roxy-terminal PRIVATE nucleo)
# Junto al ejecutable, para usarlo sin instalar.
configure_file(recursos/roxy.svg recursos/roxy.svg COPYONLY)

enable_testing()
add_executable(pruebas tests/pruebas.cpp)
target_link_libraries(pruebas PRIVATE nucleo)
# Un servidor SSH mínimo, solo en 127.0.0.1, para probar la conexión de verdad.
add_executable(servidor_prueba tests/servidor_prueba.cpp)
target_link_libraries(servidor_prueba PRIVATE PkgConfig::TERMINAL util)
# La forma sencilla de hacer un servidor con libssh está marcada como antigua.
target_compile_options(servidor_prueba PRIVATE -Wno-deprecated-declarations)
add_executable(pruebas_ssh tests/pruebas_ssh.cpp)
target_link_libraries(pruebas_ssh PRIVATE nucleo)
foreach(grupo llaves terminal caudal entrar cortes sftp copias edicion)
  add_test(NAME ssh-${grupo} COMMAND pruebas_ssh $<TARGET_FILE:servidor_prueba> ${grupo})
endforeach()
set_tests_properties(ssh-sftp ssh-copias ssh-edicion PROPERTIES SKIP_RETURN_CODE 77)
add_executable(pruebas_datos tests/pruebas_datos.cpp)
target_link_libraries(pruebas_datos PRIVATE nucleo)
add_test(NAME datos COMMAND pruebas_datos)
add_test(NAME pruebas COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas)
add_test(NAME seleccion COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas seleccion)
add_test(NAME gestor COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas gestor)
add_test(NAME abrir COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas abrir)
add_test(NAME bienvenida COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas bienvenida)
add_test(NAME comandos COMMAND pruebas ${CMAKE_BINARY_DIR}/capturas comandos)

configure_file(data/roxy-terminal.desktop roxy-terminal.desktop @ONLY)
install(TARGETS roxy-terminal DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_BINARY_DIR}/roxy-terminal.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES recursos/roxy.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/roxy-terminal)
install(FILES data/copyright DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/roxy-terminal)
set(ICONOS ${CMAKE_INSTALL_DATADIR}/icons/hicolor)
foreach(lado 16 22 24 32 48 64 128 256 512)
  install(FILES recursos/png/roxy-${lado}.png DESTINATION ${ICONOS}/${lado}x${lado}/apps RENAME roxy-terminal.png)
endforeach()
install(FILES recursos/roxy.svg DESTINATION ${ICONOS}/scalable/apps RENAME roxy-terminal.svg)

# cpack --config build/CPackConfig.cmake -G DEB
set(CPACK_GENERATOR DEB)
set(CPACK_PACKAGE_NAME roxy-terminal)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "Ricardo Escobedo")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Terminal SSH y archivos por SFTP para Cutefish")
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)
set(CPACK_STRIP_FILES ON)
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
  OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION net)
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS gnome-keyring)
include(CPack)
