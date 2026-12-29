# modules.md — Mapa de Módulos e Funções Reutilizáveis (Alt-UlanziDial)

Este documento cataloga os módulos reutilizáveis do projeto para evitar duplicação de código (DRY). Consulte este mapa antes de criar novos utilitários ou funções.

---

## 1. Núcleo Compartilhado (`src/common/`)
Biblioteca estática `alt_ulanzi_common`, reutilizada por `AltUlanziDial.exe`, `install.exe`, `uninstall.exe` e `alt_ulanzi_tests.exe`.

| Arquivo | Símbolo / Função / Classe | Descrição |
|---------|---------------------------|-----------|
| `src/common/app_constants.h` | `kAppName`, `kAppDisplayName`, `kAppVersion`, `kAppAuthor`, `kAppAuthorByline`, `kAppPublisher`, `kAppGitUrl`, `kRunRegPath`, `kUninstallRegPath`, `kSingleInstanceMutexName`, `kResId*` | Constantes globais de identidade (`Alt-UlanziDial` / `Bored-AI-2103`), Registro HKCU, IPC, recursos RCDATA e tempos do protocolo. |
| `src/common/tea_protocol.h` / `.cpp` | `tea_encrypt_block`, `tea_decrypt_block` | Cifra e decifra blocos de 64 bits usando TEA (32 rodadas, little-endian) compatível com `python/ulanzi_dial.py`. |
| `src/common/tea_protocol.h` / `.cpp` | `encrypt_frame`, `decrypt_frame`, `build_heartbeat_frame` | Codifica/decodifica frames BLE de 20/16 bytes e gera o frame de heartbeat de 1 s. |
| `src/common/tea_protocol.h` / `.cpp` | `parse_dial_event`, `is_rotation_func`, `supports_long_press_func` | Extrai `DialEvent` (`func_id`, `state`) de pacotes `0x8B` e classifica capacidades dos comandos. |
| `src/common/action_model.h` / `.cpp` | `ActionKind`, `ActionSpec`, `ButtonConfig`, `AppConfig`, `make_default_config` | Modelo de dados dos 10 comandos do Dial e padrões de fábrica equivalentes ao `python/ulanzi_dial.py`. |
| `src/common/action_model.h` / `.cpp` | `format_vk_name`, `format_action_display` | Formata códigos virtuais `VK_*` e `ActionSpec` para exibição amigável em pt-BR. |
| `src/common/action_model.h` / `.cpp` | `serialize_action`, `deserialize_action`, `serialize_config_ini`, `deserialize_config_ini`, `load_config_file`, `save_config_file` | Persistência UTF-8 de configurações em `config.ini` com validação e limites seguros. |
| `src/common/long_press_detector.h` / `.cpp` | `LongPressDetector` (`on_event`, `poll_expired`, `next_deadline_ms`, `reset`) | Máquina de estados determinística para toque curto, toque longo e rotação imediata (independente de I/O). |
| `src/common/win_utils.h` / `.cpp` | `utf8_to_wide`, `wide_to_utf8` | Conversão UTF-8 ↔ UTF-16 nativa Win32. |
| `src/common/win_utils.h` / `.cpp` | `get_default_install_dir`, `get_config_dir`, `get_config_file_path`, `get_start_menu_dir`, `get_current_exe_path` | Resolução de diretórios do usuário (`SHGetKnownFolderPath`) e executável corrente. |
| `src/common/win_utils.h` / `.cpp` | `is_autostart_enabled`, `set_autostart_enabled` | Leitura e escrita da inicialização automática em `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`. |
| `src/common/win_utils.h` / `.cpp` | `create_windows_shortcut` | Criação de atalhos `.lnk` via COM `IShellLinkW`. |
| `src/common/win_utils.h` / `.cpp` | `register_uninstall_entry`, `unregister_uninstall_entry` | Registro e remoção em *Aplicativos Instalados* (`HKCU\...\Uninstall\AltUlanziDial`). |
| `src/common/win_utils.h` / `.cpp` | `InstalledAppInfo`, `has_existing_installation_at`, `detect_existing_installation` | Detecção reutilizável de instalação anterior via Registro `Uninstall` ou pasta padrão (compartilhada entre `install.exe` e `uninstall.exe`). |
| `src/common/win_utils.h` / `.cpp` | `stop_running_app_instance`, `notify_running_app_show_config`, `monotonic_ms` | IPC para encerramento limpo / foco da janela de configuração e relógio monotônico Win32. |
| `src/common/win_utils.h` / `.cpp` | `get_dpi_for_window_or_system`, `compute_window_size_for_dpi` | Utilitários compartilhados de DPI multi-monitor (`GetDpiForWindow` e `AdjustWindowRectExForDpi`) usados por todas as janelas Win32. |

---

## 2. Aplicativo Principal (`src/app/`)

| Arquivo | Símbolo / Função / Classe | Descrição |
|---------|---------------------------|-----------|
| `src/app/ble_client.h` / `.cpp` | `parse_mac_address`, `format_mac_address`, `find_paired_dial_addresses`, `find_paired_dial_address` | Conversão de endereços MAC e listagem multi-candidato de Dials pareados no Windows via SetupAPI. |
| `src/app/ble_client.h` / `.cpp` | `BleDialClient` | Cliente BLE GATT em thread dedicada (serviço `0x1971`, `IGattSession` com `MaintainConnection`, scan fallback `BluetoothLEAdvertisementWatcher`, heartbeat TEA e backoff progressivo). |
| `src/app/action_executor.h` / `.cpp` | `execute_action` | Despacha atalhos de teclado e teclas de mídia via `SendInput` e bloqueio de tela via `LockWorkStation`. |
| `src/app/tray_icon.h` / `.cpp` | `TrayIcon` | Ícone na bandeja do sistema (`Shell_NotifyIconW`), tooltip dinâmico, menu *Configurar... / About / Sair* ancorado fora da taskbar por monitor e recuperação em `TaskbarCreated`. |
| `src/app/hotkey_control.h` / `.cpp` | `ActionPickerControl` (`reposition`) | Controle Win32 (subclasse de `EDIT` + botão `▾`) para captura ao vivo de atalhos, seleção de mídia/sistema e reposicionamento em mudança de DPI. |
| `src/app/config_window.h` / `.cpp` | `ConfigWindow` | Janela Win32 DPI-aware de configuração dos 10 botões (`ID` + `Custom Name`), toque longo, MAC opcional, autostart e status BLE. |
| `src/app/about_window.h` / `.cpp` | `AboutWindow` | Janela Win32 *About* seguindo `visual-identity/about.jpeg` (card superior, versão, timestamp real de build, histórico completo e botão OK com suporte a `Enter`/`WM_DPICHANGED`). |
| `src/app/main.cpp` | `wWinMain`, `AppController` | Ponto de entrada com instância única (Mutex), loop de mensagens e orquestração BLE ↔ UI ↔ Ações. |

---

## 3. Instalador, Desinstalador, Scripts e Testes

| Arquivo | Símbolo / Propósito | Descrição |
|---------|---------------------|-----------|
| `src/installer/install_main.cpp` | `install.exe` (`dist/install.exe`) | Instalador Win32 auto-contido com payloads `RCDATA`, confirmação de atualização, foco inteligente e suporte a `WM_DPICHANGED`. |
| `src/uninstaller/uninstall_main.cpp` | `uninstall.exe` (`dist/uninstall.exe`) | Desinstalador Win32 que encerra o app, limpa Registro/atalhos/arquivos, suporta `WM_DPICHANGED` e agenda auto-exclusão. |
| `resources/gen_build_timestamp.cmake` | `get_compiled_build_timestamp` | Gera `build_timestamp.cpp` a cada compilação para manter a data/hora da `AboutWindow` sempre atualizada. |
| `i.bat` | `.\dist\install.exe` | Atalho de lote na raiz do projeto para iniciar o instalador compilado em `dist/`. |
| `tests/test_core.cpp` | `alt_ulanzi_tests.exe` | Testes unitários (CTest) para TEA, protocolo `0x8B`, `LongPressDetector`, persistência INI, detecção de instalação e helpers de identidade/DPI. |

---

## 4. Identidade Visual (`visual-identity/`)
**Convenção obrigatória do projeto:** Todos os ativos de identidade visual residem em `visual-identity/`.

| Arquivo | Recurso Win32 | Uso |
|---------|---------------|-----|
| `visual-identity/ulanzi-dial-app.ico` | `kResIdAppIcon` (`101`) | Ícone principal dos executáveis (`AltUlanziDial.exe`, `install.exe`, `uninstall.exe`), janelas, atalhos e registro *Aplicativos Instalados*. |
| `visual-identity/ulanzi-dial-tray.ico` | `kResIdTrayIcon` (`102`) | Ícone dedicado da bandeja do sistema (*system tray*) carregado por `TrayIcon`. |
| `visual-identity/about.jpeg` | Referência de layout | Padrão visual seguido pela `AboutWindow`. |
