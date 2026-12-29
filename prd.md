# PRD — Alt-UlanziDial (C++ Win32)

## 1. Visão Geral
O **Alt-UlanziDial** (autor: `Bored-AI-2103`) é uma aplicação nativa para Windows escrita em **C++ (Win32)** que substitui o software proprietário *Ulanzi Studio* para controlar o dispositivo **Ulanzi D100H (Dial)** via Bluetooth Low Energy (BLE). O aplicativo executa discretamente na bandeja do sistema (*system tray*), mantém comunicação contínua com o Dial utilizando o protocolo validado em `python/ulanzi_dial.py` e permite ao usuário mapear cada botão (toque curto e toque longo) e o botão giratório para atalhos de teclado, funções de mídia e ações do Windows, contando com instalador (`install.exe` / `i.bat`) e desinstalador (`uninstall.exe`) nativos.

---

## 2. Problema
O *Ulanzi Studio* oficial é pesado, intrusivo e rígido na personalização das ações do Ulanzi D100H. Embora exista um protótipo funcional em Python (`python/ulanzi_dial.py`), ele depende de ambiente Python/bibliotecas (`bleak`, `pynput`), exige execução via terminal, não possui interface gráfica para remapeamento dinâmico, não roda na bandeja do sistema e não possui instalador/desinstalador amigável para uso diário no Windows.

---

## 3. Objetivos e Métricas de Sucesso
- **Objetivo 1 — Independência e leveza nativa:** Substituir o script Python por um executável C++ Win32 nativo sem runtime externo.
  - *Métrica:* Binário nativo funcional iniciando em < 500 ms e consumindo < 15 MB de RAM em execução contínua.
- **Objetivo 2 — Paridade total de protocolo com `python/ulanzi_dial.py`:** Comunicar via BLE GATT (serviço `0x1971`, características `0xFD00`/`0xFD01`) com criptografia TEA, heartbeat de 1 s, sessão estável (`IGattSession`), reconexão com backoff e fallback via scan BLE ativo (`BluetoothLEAdvertisementWatcher`).
  - *Métrica:* 100% dos testes unitários de TEA, parsing de frames, máquina de estados e utilitários aprovados.
- **Objetivo 3 — Configuração intuitiva e persistente:** Permitir configurar nomes customizados (`Custom Name`), atalhos de teclado, funções de mídia e ações do sistema via interface Win32 DPI-aware acessível pela traybar.
  - *Métrica:* Alterações salvas passam a valer imediatamente sem reiniciar o aplicativo e persistem em `%AppData%\AltUlanziDial\config.ini`.
- **Objetivo 4 — Instalação e atualização limpas por usuário:** Disponibilizar `dist/install.exe` (acionável por `i.bat`) e `uninstall.exe` nativos sem necessidade de elevação UAC, com detecção de versões anteriores.
  - *Métrica:* Instalação, atualização, atalho no Menu Iniciar, entrada em *Aplicativos Instalados*, autostart opcional e remoção completa funcionando sem erros.

---

## 4. Fora de Escopo (Non-Goals)
- Pareamento Bluetooth inicial (o usuário pareia o Ulanzi Dial nas Configurações de Bluetooth do Windows).
- Suporte a outros sistemas operacionais (Linux/macOS) ou outros modelos fora do protocolo Ulanzi D100H.
- Macros complexas multi-etapas com atrasos/scripts ou múltiplos perfis por aplicativo ativo.

---

## 5. Histórias de Usuário
- **Como usuário do Ulanzi Dial**, quero que o Alt-UlanziDial rode silenciosamente na bandeja do sistema com seu ícone oficial (`visual-identity/ulanzi-dial-tray.ico`).
- **Como usuário**, quero clicar com o botão direito no ícone da traybar (sem que cliques com o botão esquerdo façam nada e sem o menu cobrir a barra de tarefas) e escolher **Configurar...**, **About** ou **Sair**.
- **Como usuário**, quero ver todos os 10 controles identificados por `"Descrição (ID)"` com coluna **Custom Name** editável e configurar **Ação Curta / Giro** e **Ação Longa** (tempo configurável), sem perda de layout ao mover a janela entre monitores com DPIs diferentes.
- **Como usuário**, quero que o app mantenha a conexão BLE estável após reinicializações do Windows sem oscilar *Connected / Not connected* e detecte via scan BLE caso o Dial mude de endereço MAC.
- **Como usuário**, quero instalar ou atualizar o Alt-UlanziDial facilmente via `install.exe` (`i.bat`), recebendo confirmação ao atualizar uma versão anterior (com foco já posicionado no botão **Atualizar**).

---

## 6. Requisitos Funcionais

### RF01 — Protocolo BLE, Sessão Estável e Criptografia TEA
- Descobrir todos os candidatos `Ulanzi Dial` pareados no Windows via SetupAPI (`BTHLE\DEV_...`), com fallback automático por scan BLE ativo (`BluetoothLEAdvertisementWatcher`) quando não houver candidato ou após falhas consecutivas.
- Consultar diretamente o serviço GATT `00001971-0000-1000-8000-00805f9b34fb` priorizando `BluetoothCacheMode_Cached` (sem tocar no serviço HID `0x1812`), manter sessão via `IGattSession` (`MaintainConnection = true`) e aplicar retentativas tolerantes no `CCCD` e heartbeat pós-boot com backoff progressivo.
- Cifra/decifra TEA (32 rodadas, `DELTA = 0x9E3779B9`, chave `CABAA5CA6D8A2ABCBA9E5ACACA8BB89B`) e heartbeat a cada `1000 ms` (`06 01 23 00 01`).

### RF02 — Mapeamento de Comandos e Detecção Curto/Longo
- Suportar os 10 IDs de comando do Dial (`0x01`–`0x0A`) com padrões iniciais idênticos ao `python/ulanzi_dial.py`.
- Toque curto e toque longo configuráveis para `0x01`–`0x06` e `0x08` (padrão `600 ms`); ação imediata para `0x07`, `0x09` e `0x0A`.

### RF03 — Execução de Ações no Windows
- Atalhos de teclado e funções de mídia via `SendInput`; `Bloquear Tela` via `LockWorkStation()`.

### RF04 — Bandeja do Sistema (System Tray)
- Instância única (Mutex), ícone dedicado (`visual-identity/ulanzi-dial-tray.ico`), tooltip com status BLE, clique esquerdo sem ação, menu no clique direito ancorado fora da barra de tarefas (**Configurar...**, **About**, **Sair**) e recuperação em `TaskbarCreated`.

### RF05 — Janelas de Configuração e About
- **Configurar:** Coluna `ID` no formato `"Descrição (ID)"`, coluna `Custom Name` editável, captura de atalho ao vivo + seletor `▾` de mídia/sistema para Ação Curta e Ação Longa, tempo de toque longo, MAC manual opcional, autostart, status BLE + botão Reconectar, e suporte completo a `WM_DPICHANGED` (`AdjustWindowRectExForDpi`).
- **About:** Segue o padrão `visual-identity/about.jpeg` com card superior, ícone 64px, título `Alt-UlanziDial`, autor `by Bored-AI-2103`, versão, timestamp real da última compilação, histórico completo de atualizações e botão **OK**.

### RF06 — Instalador (`dist/install.exe` / `i.bat`) e Desinstalador (`uninstall.exe`)
- `install.exe` Win32 C++ auto-contido (embute `AltUlanziDial.exe` e `uninstall.exe`), publicado automaticamente em `dist/install.exe`, com escolha de pasta (padrão `%LocalAppData%\AltUlanziDial`), detecção e confirmação de atualização (foco inicial no botão **Atualizar**), atalho no Menu Iniciar, registro em *Aplicativos Instalados* (`Publisher = Bored-AI-2103`) e suporte a `WM_DPICHANGED`.
- `uninstall.exe` Win32 C++ com confirmação, opção para remover `config.ini`, encerramento seguro do app ativo e auto-exclusão limpa.

---

## 7. Requisitos Não-Funcionais
- Windows 10 (1809+) e Windows 11 (x64), C++20, MinGW-W64 com linkagem estática da runtime C++, execução `asInvoker` (sem UAC), DPI Awareness (`PerMonitorV2` com `AdjustWindowRectExForDpi`), thread BLE dedicada e thread-safety.

---

## 8. Arquitetura Técnica
- `src/common/`: `app_constants`, `win_utils`, `tea_protocol`, `action_model`, `long_press_detector`.
- `src/app/`: `ble_client`, `action_executor`, `tray_icon`, `hotkey_control`, `config_window`, `about_window`, `main`.
- `src/installer/`: `install_main`.
- `src/uninstaller/`: `uninstall_main`.
- `visual-identity/`: `ulanzi-dial-app.ico`, `ulanzi-dial-tray.ico`, `about.jpeg`.
- `resources/`: `app.manifest`, `app.rc`, `installer.rc.in`, `no_default_manifest.specs`, `gen_build_timestamp.cmake`.
- `python/`: `ulanzi_dial.py` (referência original do protocolo).
- `dist/` & `i.bat`: saída publicada automaticamente pelo CMake (`.\dist\install.exe`).
- `tests/`: `test_core.cpp` (CTest).

---

## 9. Questões em Aberto
Nenhuma pendência aberta.

---

## 10. Cronograma e Marcos
1. Base, CMake, recursos e módulos `src/common/` + testes unitários (Concluído).
2. Camada BLE (`0x1971`, `IGattSession`, scan BLE) e executor de ações Win32 (Concluído).
3. Interface Win32 (System Tray, Configuração e About com DPI multi-monitor) (Concluído).
4. Instalador (`dist/install.exe` + `i.bat`) e Desinstalador (`uninstall.exe`) nativos (Concluído).
5. Consolidação e alinhamento integral entre código, waves e documentação (Concluído — `v1.0.11`).

## 11. Nome do arquivo PRD
'prd.md'
