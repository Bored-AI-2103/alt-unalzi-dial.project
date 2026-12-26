# Wave 1 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.0` → `v1.0.2`)  
**Data:** 2026-12-26

---

## 1. Demandas Originais (Entrada)
- Criar o aplicativo desktop Windows **AltUlanziDial** em **C++ (Win32)** baseado no protocolo validado em `ulanzi_dial.py`.
- Executar na bandeja do sistema (*traybar*) com ícone dedicado.
- Menu de contexto ao clicar com o botão direito no ícone da traybar com as opções **Configurar** e **Sair**.
- Janela **Configurar** listando todos os botões/controles mapeados do Dial em caixas de texto com campos ao lado para capturar teclas de atalho e/ou funções de mídia do Windows (Volume +, Volume -, Mudo, Play/Pause, etc.).
- Disponibilizar instalador (`install.exe`) e desinstalador (`uninstall.exe`) nativos.
- Aplicar os ícones oficiais da pasta `visual-identity/` (`ulanzi-dial-app.ico` e `ulanzi-dial-tray.ico`) e manter a convenção de sempre buscar ativos de identidade visual nessa pasta.
- Investigar e corrigir o encerramento inesperado do aplicativo poucos segundos após abrir.

---

## 2. Decisões Alinhadas com o Usuário
- **Nome oficial:** `AltUlanziDial` (grafia do dispositivo Ulanzi).
- **Toque curto + Toque longo:** Suportados na janela de configuração para os botões `0x01`–`0x06` e `0x08` (tempo padrão `600 ms`, configurável entre `200` e `3000 ms`).
- **Escopo do instalador:** Por usuário (`%LocalAppData%\AltUlanziDial`), sem exigir UAC/Admin, com atalho no Menu Iniciar e registro em *Aplicativos Instalados*.
- **Recursos extras incluídos na Wave 1:**
  - Reconexão automática BLE quando o Dial desconecta ou sai de standby.
  - Opção para iniciar automaticamente com o Windows (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run`).
  - Ação de sistema **Bloquear Tela** (`LockWorkStation`) além de atalhos de teclado e funções de mídia.
  - Rótulos dos botões editáveis pelo usuário.

---

## 3. Entregas Executadas

### v1.0.0 — Implementação Base
- **Núcleo compartilhado (`src/common/`):**
  - `app_constants.h`: constantes de identidade, Registro HKCU, IPC, recursos e tempos do protocolo.
  - `tea_protocol.h/.cpp`: criptografia TEA (32 rodadas), heartbeat de 1 s e parser `0x8B` com paridade byte a byte com `ulanzi_dial.py`.
  - `action_model.h/.cpp`: modelo dos 10 comandos (`0x01`–`0x0A`), formatação em pt-BR e persistência em `%AppData%\AltUlanziDial\config.ini`.
  - `long_press_detector.h/.cpp`: máquina de estados determinística para toque curto, toque longo e rotação imediata.
  - `win_utils.h/.cpp`: utilitários Win32 compartilhados (UTF-8/UTF-16, diretórios do usuário, autostart `Run`, atalhos `.lnk`, registro `Uninstall` e IPC).
- **Aplicativo principal (`src/app/` → `build/AltUlanziDial.exe`):**
  - `ble_client.h/.cpp`: descoberta de Dial pareado via SetupAPI + cliente BLE GATT nativo via WinRT COM ABI (`0000fd00` / `0000fd01`), heartbeat e reconexão automática.
  - `action_executor.h/.cpp`: execução de atalhos de teclado e teclas de mídia via `SendInput`, além de `LockWorkStation`.
  - `tray_icon.h/.cpp`: ícone na bandeja do sistema, tooltip dinâmico, menu *Configurar...* / *Sair* e recuperação em `TaskbarCreated`.
  - `hotkey_control.h/.cpp`: controle Win32 customizado para captura ao vivo de atalhos + seletor popup `▾` de funções de mídia/sistema.
  - `config_window.h/.cpp`: janela DPI-aware para edição dos 10 comandos, tempo de toque longo, MAC opcional, autostart e status BLE + botão Reconectar.
  - `main.cpp`: instância única via Mutex e orquestração completa.
- **Instalador e Desinstalador (`build/install.exe` e `build/uninstall.exe`):**
  - `src/installer/install_main.cpp` + `resources/installer.rc.in`: instalador auto-contido com payloads `RCDATA` embutidos, seleção de pasta, atalhos no Menu Iniciar, registro em *Aplicativos Instalados*, autostart opcional e modo silencioso `/S`.
  - `src/uninstaller/uninstall_main.cpp`: encerramento seguro da instância ativa, remoção de Registro/atalhos/arquivos (com opção de remover `config.ini`) e auto-exclusão limpa.
- **Build, Recursos e Testes:**
  - `CMakeLists.txt` (MinGW-W64 C++20 com runtime estática e `resources/no_default_manifest.specs` para evitar colisão de `.rsrc` com `default-manifest.o`).
  - `tests/test_core.cpp`: suíte CTest com vetores ouro TEA de `ulanzi_dial.py`, `LongPressDetector` e round-trip de `config.ini`.
  - Documentação: `PRD.md`, `MODULES.md`, `CHANGELOG.md`, `README.md` e `software-definitions.txt`.

### v1.0.1 — Identidade Visual Oficial (`visual-identity/`)
- Integrados `visual-identity/ulanzi-dial-app.ico` (`kResIdAppIcon = 101`, 7 resoluções 16–256 px) para os executáveis/janelas/atalhos/instalador e `visual-identity/ulanzi-dial-tray.ico` (`kResIdTrayIcon = 102`, 6 resoluções 16–64 px) dedicado à traybar.
- Removido o ícone provisório `resources/app.ico` e documentada a convenção de `visual-identity/`.

### v1.0.2 — Correção de Crash em Release (`0xC0000005`)
- **Causa raiz:** `IBluetoothLEDevice3Abi` e `IBluetoothLEDeviceStatics2Abi` em namespace anônimo faziam o GCC 16 (`-O3`/`-fdevirtualize`) eliminar chamadas virtuais, gerando Access Violation ao consultar serviços GATT.
- **Correção:** Movidas as interfaces para `altulanzi::winrt_abi` (external linkage) e transferida a posse do `HANDLE` de evento para o objeto COM `AsyncWaitHandler`.

---

## 4. Validações Concluídas
- Build `Release` limpo (0 erros, 0 warnings) gerando `AltUlanziDial.exe`, `uninstall.exe`, `install.exe` e `alt_ulanzi_tests.exe` sem dependências de DLLs externas do MinGW.
- `ctest` (`core_unit_tests`): 100% aprovado.
- Verificação dos recursos embutidos (`MANIFEST`, `APP_ICON`, `TRAY_ICON`, `APP_RCDATA`, `UNINST_RCDATA`) e teste completo de extração SHA-256 + remoção (`install.exe /S` → `uninstall.exe /S`).
- Teste de estabilidade em execução contínua do binário `Release` confirmando eliminação do crash `0xC0000005`.
