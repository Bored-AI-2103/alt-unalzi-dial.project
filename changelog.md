# changelog.md — Alt-UlanziDial

Todas as alterações relevantes do projeto estão registradas neste arquivo (espelhadas também nos cabeçalhos dos respectivos arquivos de código).

## [v1.0.11] - 2026-12-29 (Consolidação & Correção Integral de Divergências / Wave 10)
### Corrigido / Aprimorado
- **Estabilidade e descoberta BLE pós-reset (`src/app/ble_client.h` v1.1, `src/app/ble_client.cpp` v1.2):**
  - Acesso direto ao serviço proprietário `00001971-0000-1000-8000-00805f9b34fb` priorizando `BluetoothCacheMode_Cached` (com fallback `Uncached`), ignorando explicitamente o serviço HID `0x1812` do Windows.
  - Ativação de `IGattSession` (`MaintainConnection = true`) e abertura compartilhada (`OpenAsync`), até 3 retentativas tolerantes no `CCCD` e no heartbeat pós-boot, backoff progressivo (`2.5 s` → `12 s`) e remoção de `IClosable::Close()` agressivo durante falhas de descoberta, eliminando a oscilação *Connected* ↔ *Not connected* nos Dispositivos do Windows.
  - Listagem multi-candidato `find_paired_dial_addresses()` + fallback automático de scan BLE ativo via `BluetoothLEAdvertisementWatcher` (paridade com `python/ulanzi_dial.py`) para detectar quando o Dial muda de endereço MAC aleatório.
- **DPI multi-monitor preciso em todas as janelas (`src/common/win_utils.h/.cpp` v1.2):**
  - Centralizados `get_dpi_for_window_or_system` (`GetDpiForWindow`) e `compute_window_size_for_dpi` (`AdjustWindowRectExForDpi`), aplicados em `config_window.cpp` (v1.2), `about_window.cpp` (v1.2), `install_main.cpp` (v1.3) e `uninstall_main.cpp` (v1.2), incluindo handlers `WM_DPICHANGED` também no instalador e desinstalador.
- **Posicionamento do menu da traybar por monitor (`src/app/tray_icon.cpp` v1.6):**
  - Detecção da borda da taskbar comparando `mi.rcWork` contra `mi.rcMonitor` no monitor exato do clique (com fallback `SHAppBarMessage` para taskbar em auto-hide).
- **Padronização de identidade e metadados (`Alt-UlanziDial` / `Bored-AI-2103`):**
  - `src/common/app_constants.h` (v1.6), `resources/app.rc` (v1.6), `resources/installer.rc.in` (v1.5), `src/app/main.cpp` (v1.6), `src/app/tray_icon.cpp` (v1.6), `src/app/config_window.cpp` (v1.2), `src/app/about_window.cpp` (v1.2), `src/installer/install_main.cpp` (v1.3) e `src/uninstaller/uninstall_main.cpp` (v1.2) padronizados com `Alt-UlanziDial` e autor/publisher `Bored-AI-2103` (mantendo pastas/chaves internas `AltUlanziDial` para total retrocompatibilidade).
- **Refinamentos na janela About e no Instalador:**
  - Item de menu padronizado como `About` e título `About — Alt-UlanziDial`, suporte a tecla `Enter` (`DM_GETDEFID`), histórico completo cobrindo todas as waves (`Wave 1` a `v1.0.11`) e timestamp real de compilação regenerado a cada build via `resources/gen_build_timestamp.cmake` (v1.0).
  - Foco inicial explícito no instalador tanto em atualização (botão **Atualizar**) quanto em instalação nova (campo de pasta).
- **Integração `dist/install.exe` para `i.bat` (`CMakeLists.txt` v1.9):**
  - Etapa `POST_BUILD` publica automaticamente `install.exe`, `uninstall.exe` e `AltUlanziDial.exe` na pasta `dist/`, tornando `i.bat` (`.\dist\install.exe`) imediatamente funcional.
- **Testes e Documentação:**
  - `tests/test_core.cpp` (v1.2): adicionados testes unitários para constantes de identidade e cálculo de dimensões por DPI.
  - Sincronizados `prd.md`, `modules.md`, `readme.md`, `software-definitions.md` e `waves/wave10.md` (nomes lowercase e referência a `python/ulanzi_dial.py`).

## [v1.0.10] - 2026-12-26 (Wave 9)
### Alterado
- **Nome e autor na janela About:** Atualizada `src/app/about_window.cpp` (v1.1) para exibir `Alt-UlanziDial` como nome da aplicação e `by Bored-AI-2103` como autor.
- **Versão atualizada:** `1.0.10` em `app_constants.h`, `app.rc`, `installer.rc.in` e `CMakeLists.txt`.

## [v1.0.9] - 2026-12-26 (Wave 8)
### Adicionado
- **Opção "About..." no menu da traybar:** Adicionada em `src/app/tray_icon.h/.cpp` (`kCmdTrayAbout`) e conectada em `src/app/main.cpp` (v1.5).
- **Janela About (`AboutWindow`):** Criada em `src/app/about_window.h/.cpp` (v1.0) seguindo o padrão visual de `visual-identity/about.jpeg` — card azul-claro com ícone 64px (`ulanzi-dial-app.ico`), nome da aplicação, descrição/autor, versão + data/hora de compilação, caixa de histórico de atualizações (mais recentes primeiro) em fonte monoespaçada, botão **OK** estilizado e suporte a `WM_DPICHANGED`.
- **Versão atualizada:** `1.0.9` em `app_constants.h`, `app.rc`, `installer.rc.in` e `CMakeLists.txt`.

## [v1.0.8] - 2026-12-26 (Wave 7)
### Adicionado / Alterado
- **Foco inicial no botão Atualizar:** Em `src/installer/install_main.cpp` (v1.2), quando o instalador abre em modo de atualização, o foco inicial vai diretamente para o botão **Atualizar**.
- **Menu da traybar sem cobrir a barra de tarefas:** Em `src/app/tray_icon.cpp` (v1.4), `show_context_menu` utiliza `MonitorFromPoint`, `GetMonitorInfoW` (`rcWork`) e `SHAppBarMessage(ABM_GETTASKBARPOS)` para ancorar o menu fora da área da barra de tarefas.
- **Colunas ID e Custom Name na janela de configurações:** Em `src/app/config_window.cpp` (v1.1), a coluna `ID` passou a exibir `"Descrição (ID)"` (ex.: `"Superior Esquerda (0x01)"`) e a coluna de rótulo editável foi renomeada para `"Custom Name"`.
- **Suporte a mudança de monitor / DPI (`WM_DPICHANGED`):** Em `src/app/config_window.h/.cpp` (v1.1) e `src/app/hotkey_control.h/.cpp` (v1.1), implementado tratamento de `WM_DPICHANGED` com recriação de fontes e relayout proporcional de todos os controles.
- **Verificação de "Modo de Compatibilidade" no instalador:** Confirmado em `src/installer/install_main.cpp` que a opção não está presente no instalador.
- **Versão atualizada:** `1.0.8` em `app_constants.h`, `app.rc`, `installer.rc.in` e `CMakeLists.txt`.

## [v1.0.7] - 2026-12-26 (Wave 6)
### Alterado
- **Botão esquerdo na traybar sem ação:** Atualizado `kWmTrayCallback` em `src/app/main.cpp` (v1.4) para abrir o menu apenas em `WM_RBUTTONUP` e `WM_CONTEXTMENU`, ignorando cliques com o botão esquerdo.

## [v1.0.6] - 2026-12-26 (Wave 5)
### Alterado
- **Menu da traybar no botão direito e esquerdo:** Atualizado `kWmTrayCallback` em `src/app/main.cpp` (v1.3) para abrir o menu também em `WM_RBUTTONUP` e `WM_CONTEXTMENU` (além de `WM_LBUTTONUP` e `NIN_SELECT`), e ajustado `TrackPopupMenuEx` em `src/app/tray_icon.cpp` (v1.3) com `TPM_LEFTBUTTON | TPM_RIGHTBUTTON`.

## [v1.0.5] - 2026-12-26 (Wave 4)
### Verificado / Refinado
- **Menu da traybar no botão esquerdo:** Confirmada e refinada a ativação do menu ao clicar com o botão esquerdo do mouse em `src/app/main.cpp` (v1.2) usando `LOWORD(lp)` para suportar `WM_LBUTTONUP` e `NIN_SELECT`, com recompilação completa dos binários (`AltUlanziDial.exe` e `install.exe`).

## [v1.0.4] - 2026-12-26 (Wave 3)
### Adicionado / Alterado
- **Detecção e confirmação de atualização no instalador:**
  - `src/common/win_utils.h/.cpp` (v1.1): centralizadas `InstalledAppInfo`, `has_existing_installation_at` e `detect_existing_installation` para detectar instalações anteriores via Registro `Uninstall` ou pasta padrão.
  - `src/installer/install_main.cpp` (v1.1): ao encontrar uma versão anterior instalada (no início ou caso o usuário aponte para outra pasta com instalação existente), exibe confirmação perguntando se deseja atualizar; ao confirmar, entra em modo atualização preservando a pasta anterior, o estado do autostart e as configurações salvas (`config.ini`).
  - `src/uninstaller/uninstall_main.cpp` (v1.1): refatorado para reutilizar `detect_existing_installation()` (DRY).
  - `tests/test_core.cpp` (v1.1): adicionado teste unitário para `has_existing_installation_at`.
  - Atualizada a versão da aplicação e metadados `VERSIONINFO` para `1.0.4` (`app_constants.h` v1.2, `app.rc` v1.2, `installer.rc.in` v1.1, `CMakeLists.txt` v1.5).

## [v1.0.3] - 2026-12-26 (Wave 2)
### Alterado
- **Menu da traybar no botão esquerdo:** Alterada a ativação do menu da aplicação em `src/app/main.cpp` (v1.1) para abrir ao clicar com o botão esquerdo do mouse (`WM_LBUTTONUP`) no ícone da traybar e ajustado `TrackPopupMenuEx` com `TPM_LEFTBUTTON` em `src/app/tray_icon.cpp` (v1.2).

## [v1.0.2] - 2026-12-26
### Corrigido
- **Crash ao iniciar (`0xC0000005` em Release `-O3`):** Em `src/app/ble_client.cpp` (v1.1), movidas as interfaces WinRT ABI auxiliares `IBluetoothLEDevice3Abi` e `IBluetoothLEDeviceStatics2Abi` para o namespace `altulanzi::winrt_abi` (external linkage), impedindo que `-fdevirtualize` do GCC 16 substituísse chamadas virtuais por código inválido (`.cold`).
- **Segurança de ciclo de vida assíncrono:** `AsyncWaitHandler` agora detém a posse do `HANDLE` de evento (fechado apenas no destrutor COM), eliminando risco de `SetEvent` após cancelamento/timeout.

## [v1.0.1] - 2026-12-26
### Alterado
- **Identidade Visual (`visual-identity/`):**
  - Substituído o ícone provisório (`resources/app.ico`) pelos ativos oficiais em `visual-identity/ulanzi-dial-app.ico` (recurso `101` — executáveis, janelas, atalhos e instalador/desinstalador) e `visual-identity/ulanzi-dial-tray.ico` (recurso `102` — bandeja do sistema).
  - Atualizados `src/common/app_constants.h` (v1.1), `resources/app.rc` (v1.1), `src/app/tray_icon.cpp` (v1.1), `CMakeLists.txt` (v1.4), `MODULES.md`, `README.md` e `software-definitions.txt`.

## [v1.0.0] - 2026-12-26
### Adicionado
- **Documentação e Arquitetura:** Criação de `PRD.md`, `MODULES.md`, `README.md` e configuração de build `CMakeLists.txt` (v1.0 → v1.3, incluindo `resources/no_default_manifest.specs` para evitar conflito de `.rsrc` com `default-manifest.o` do WinLibs UCRT).
- **Núcleo compartilhado (`src/common/`):**
  - `app_constants.h` (v1.0): constantes de identidade, Registro HKCU, IPC e recursos.
  - `tea_protocol.h/.cpp` (v1.0): criptografia TEA (32 rodadas) e parser de pacotes `0x8B` com paridade byte a byte com `ulanzi_dial.py`.
  - `action_model.h/.cpp` (v1.0): modelo dos 10 comandos do Dial, formatação em pt-BR e persistência em `config.ini`.
  - `long_press_detector.h/.cpp` (v1.0): detector determinístico de toque curto, toque longo e rotação imediata.
  - `win_utils.h/.cpp` (v1.0): utilitários Win32 compartilhados (UTF-8/16, diretórios do usuário, autostart `Run`, atalhos `.lnk`, registro `Uninstall` e IPC).
- **Aplicativo principal (`src/app/` → `AltUlanziDial.exe`):**
  - `ble_client.h/.cpp` (v1.0): descoberta de Dial pareado via SetupAPI + cliente BLE GATT nativo via WinRT COM ABI com heartbeat de 1 s e reconexão automática.
  - `action_executor.h/.cpp` (v1.0): execução de atalhos de teclado e teclas de mídia via `SendInput`, além de `LockWorkStation`.
  - `tray_icon.h/.cpp` (v1.0): ícone customizado multi-resolução na traybar com menu de contexto (*Configurar...* e *Sair*) e recuperação em `TaskbarCreated`.
  - `hotkey_control.h/.cpp` (v1.0): captura ao vivo de atalhos de teclado combinada com seletor rápido de funções de mídia/sistema.
  - `config_window.h/.cpp` (v1.0): janela DPI-aware para edição dos rótulos, ações curtas/longas, tempo de toque longo, MAC opcional, autostart e status BLE.
  - `main.cpp` (v1.0): instância única via Mutex, loop de mensagens Win32 e orquestração completa.
- **Instalador e Desinstalador nativos:**
  - `src/installer/install_main.cpp` (v1.0) + `resources/installer.rc.in` (v1.0): `install.exe` Win32 auto-contido com payloads `RCDATA` embutidos, escopo por usuário (`%LocalAppData%\AltUlanziDial`), atalhos no Menu Iniciar, registro em Aplicativos Instalados e suporte a modo silencioso (`/S`).
  - `src/uninstaller/uninstall_main.cpp` (v1.0): `uninstall.exe` Win32 com encerramento limpo do app, opção de remoção de `config.ini` e auto-exclusão segura.
- **Recursos e Testes:**
  - `resources/app.ico`, `resources/app.manifest`, `resources/app.rc` (v1.0).
  - `tests/test_core.cpp` (v1.0): suíte de testes unitários CTest cobrindo TEA (vetores ouro de `ulanzi_dial.py`), `LongPressDetector` e `ActionModel`/INI.
