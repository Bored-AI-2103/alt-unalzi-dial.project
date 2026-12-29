# ==============================================================================
#  NOME DO ARQUIVO : CMakeLists.txt
#  DESCRIÇÃO       : Configuração de build CMake para Alt-UlanziDial (core
#                    compartilhado, app Win32, uninstall.exe, install.exe com
#                    payloads embutidos via RCDATA, cópia para dist/ e testes).
#  SAÍDA DE DADOS  : Binários em build/ e instalador pronto em dist/install.exe.
#  SAÍDA DE ERROS  : Erros de configuração/compilação reportados pelo CMake.
#  VERSÃO ATUAL    : 1.9
# ------------------------------------------------------------------------------
#  HISTÓRICO DE VERSÕES (CHANGELOG):
#  [v1.0] - Versão inicial configurando biblioteca comum e testes unitários.
#           Linhas afetadas: Estrutura base inicial.
#  [v1.1] - Adicionados alvos AltUlanziDial.exe, uninstall.exe e install.exe
#           com empacotamento RCDATA via windres.
#           Linhas afetadas: 33-95.
#  [v1.2] - Renomeados alvos CMake para alt_ulanzi_installer/uninstaller com
#           OUTPUT_NAME install/uninstall para evitar conflito reservado CMake.
#           Linhas afetadas: 66-102.
#  [v1.3] - Adicionado -specs=resources/no_default_manifest.specs no MinGW para
#           evitar conflito de .rsrc com default-manifest.o do WinLibs UCRT.
#           Linhas afetadas: 31-36.
#  [v1.4] - Referenciados os ícones oficiais de visual-identity/ no instalador
#           e nas dependências de recursos.
#           Linhas afetadas: 77-89.
#  [v1.5] - Atualizada versão do projeto para 1.0.4 (Wave 3).
#           Linhas afetadas: 27-28.
#  [v1.6] - Atualizada versão do projeto para 1.0.8 (Wave 7).
#           Linhas afetadas: 30-31.
#  [v1.7] - Adicionado src/app/about_window.cpp e atualizada versão para 1.0.9
#           (Wave 8).
#           Linhas afetadas: 32, 54-60.
#  [v1.8] - Atualizada versão do projeto para 1.0.10 (Wave 9).
#           Linhas afetadas: 34-35.
#  [v1.9] - Atualizada versão para 1.0.11, timestamp dinâmico de build para a
#           AboutWindow e publicação automática em dist/install.exe para i.bat.
#           Linhas afetadas: 38-155.
# ==============================================================================

cmake_minimum_required(VERSION 3.20)
project(AltUlanziDial VERSION 1.0.11 LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)

if(MINGW)
    add_compile_options(-Wall -Wextra -Wpedantic)
    set(STATIC_RUNTIME_FLAGS -static -static-libgcc -static-libstdc++)
    set(GUI_LINK_FLAGS
        -municode
        "-specs=${CMAKE_CURRENT_SOURCE_DIR}/resources/no_default_manifest.specs"
        ${STATIC_RUNTIME_FLAGS}
    )
else()
    set(GUI_LINK_FLAGS "")
endif()

# 1. Biblioteca compartilhada (DRY: app, instalador, desinstalador e testes)
add_library(alt_ulanzi_common STATIC
    src/common/tea_protocol.cpp
    src/common/action_model.cpp
    src/common/long_press_detector.cpp
    src/common/win_utils.cpp
)
target_include_directories(alt_ulanzi_common PUBLIC src/common)
target_link_libraries(alt_ulanzi_common PUBLIC ole32 uuid shell32 advapi32 user32)

# Timestamp dinâmico regenerado quando o aplicativo principal é compilado/linkado
set(BUILD_TS_CPP "${CMAKE_CURRENT_BINARY_DIR}/build_timestamp.cpp")
if(NOT EXISTS "${BUILD_TS_CPP}")
    execute_process(
        COMMAND "${CMAKE_COMMAND}" "-DOUT_FILE=${BUILD_TS_CPP}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/resources/gen_build_timestamp.cmake"
    )
endif()

add_custom_target(refresh_build_timestamp
    COMMAND "${CMAKE_COMMAND}" "-DOUT_FILE=${BUILD_TS_CPP}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/resources/gen_build_timestamp.cmake"
    BYPRODUCTS "${BUILD_TS_CPP}"
    COMMENT "Atualizando timestamp de compilação para AboutWindow"
)

# 2. Aplicativo principal (traybar + BLE + janela de configuração + About)
add_executable(AltUlanziDial WIN32
    src/app/main.cpp
    src/app/ble_client.cpp
    src/app/action_executor.cpp
    src/app/tray_icon.cpp
    src/app/hotkey_control.cpp
    src/app/config_window.cpp
    src/app/about_window.cpp
    "${BUILD_TS_CPP}"
    resources/app.rc
)
add_dependencies(AltUlanziDial refresh_build_timestamp)
target_include_directories(AltUlanziDial PRIVATE src/app)
target_link_libraries(AltUlanziDial PRIVATE
    alt_ulanzi_common
    comctl32
    gdi32
    setupapi
    runtimeobject
    oleaut32
)
target_link_options(AltUlanziDial PRIVATE ${GUI_LINK_FLAGS})

# 3. Desinstalador nativo (uninstall.exe)
add_executable(alt_ulanzi_uninstaller WIN32
    src/uninstaller/uninstall_main.cpp
    resources/app.rc
)
set_target_properties(alt_ulanzi_uninstaller PROPERTIES OUTPUT_NAME "uninstall")
target_link_libraries(alt_ulanzi_uninstaller PRIVATE alt_ulanzi_common comctl32 gdi32)
target_link_options(alt_ulanzi_uninstaller PRIVATE ${GUI_LINK_FLAGS})

# 4. Instalador nativo auto-contido (install.exe) com payloads embutidos via RCDATA
set(APP_ICO_PATH "${CMAKE_CURRENT_SOURCE_DIR}/visual-identity/ulanzi-dial-app.ico")
set(APP_MANIFEST_PATH "${CMAKE_CURRENT_SOURCE_DIR}/resources/app.manifest")
set(APP_EXE_PATH "${CMAKE_CURRENT_BINARY_DIR}/AltUlanziDial.exe")
set(UNINSTALL_EXE_PATH "${CMAKE_CURRENT_BINARY_DIR}/uninstall.exe")

set(INSTALLER_RC_FILE "${CMAKE_CURRENT_BINARY_DIR}/installer.rc")
set(INSTALLER_RES_FILE "${CMAKE_CURRENT_BINARY_DIR}/installer.res.o")
configure_file(resources/installer.rc.in "${INSTALLER_RC_FILE}" @ONLY)

add_custom_command(
    OUTPUT "${INSTALLER_RES_FILE}"
    COMMAND "${CMAKE_RC_COMPILER}" -O coff -i "${INSTALLER_RC_FILE}" -o "${INSTALLER_RES_FILE}"
    DEPENDS AltUlanziDial alt_ulanzi_uninstaller "${INSTALLER_RC_FILE}" "${APP_ICO_PATH}" "${APP_MANIFEST_PATH}"
    COMMENT "Empacotando AltUlanziDial.exe e uninstall.exe no recurso RCDATA de install.exe"
)

add_executable(alt_ulanzi_installer WIN32
    src/installer/install_main.cpp
    "${INSTALLER_RES_FILE}"
)
set_target_properties(alt_ulanzi_installer PROPERTIES OUTPUT_NAME "install")
target_link_libraries(alt_ulanzi_installer PRIVATE alt_ulanzi_common comctl32 gdi32)
target_link_options(alt_ulanzi_installer PRIVATE ${GUI_LINK_FLAGS})

# Publica automaticamente em dist/install.exe (e binários auxiliares) para i.bat
set(DIST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dist")
add_custom_command(TARGET alt_ulanzi_installer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${DIST_DIR}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:alt_ulanzi_installer>" "${DIST_DIR}/install.exe"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:alt_ulanzi_uninstaller>" "${DIST_DIR}/uninstall.exe"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:AltUlanziDial>" "${DIST_DIR}/AltUlanziDial.exe"
    COMMENT "Publicando binários atualizados em dist/ (compatível com i.bat)"
)

# 5. Suíte de testes unitários
enable_testing()
add_executable(alt_ulanzi_tests tests/test_core.cpp)
target_link_libraries(alt_ulanzi_tests PRIVATE alt_ulanzi_common)
if(MINGW)
    target_link_options(alt_ulanzi_tests PRIVATE ${STATIC_RUNTIME_FLAGS})
endif()
add_test(NAME core_unit_tests COMMAND alt_ulanzi_tests)
