# Software Definitions — Alt-UlanziDial

## Definição Base Consolidada (`v1.0.11`)
- **Produto:** `Alt-UlanziDial` (autor: `Bored-AI-2103`, Git: `https://github.com/Bored-AI-2103`) — aplicação desktop Windows em **C++20 (Win32)** para configurar os botões e o botão giratório do **Ulanzi D100H (Dial)**, baseada no protocolo validado em `python/ulanzi_dial.py`.
- **Execução:** Roda na bandeja do sistema (*traybar*) com ícone dedicado (`visual-identity/ulanzi-dial-tray.ico`).
- **Menu da traybar:** Abre somente ao clicar com o botão direito do mouse (clique esquerdo sem ação), ancorado fora da área da barra de tarefas por monitor, exibindo status BLE, **Configurar...**, **About** e **Sair**.
- **Janela de Configuração:** Lista os 10 comandos do Dial (`0x01`–`0x0A`) com coluna `ID` (`"Descrição (ID)"`), `Custom Name` editável, captura de atalhos de teclado e seletor de funções de mídia/sistema do Windows para **Ação Curta / Giro** e **Ação Longa** (tempo configurável, padrão `600 ms`), além de MAC manual opcional, autostart com Windows e suporte completo a `WM_DPICHANGED` (`AdjustWindowRectExForDpi`).
- **Janela About:** Segue o padrão `visual-identity/about.jpeg` exibindo card superior, ícone 64px, `Alt-UlanziDial`, `by Bored-AI-2103`, versão, timestamp dinâmico da última compilação, histórico completo de atualizações e botão **OK** (suporta `Enter`/`Esc` e `WM_DPICHANGED`).
- **Comunicação BLE:** Acesso direto ao serviço GATT `0x1971`, sessão estável via `IGattSession` (`MaintainConnection`), retentativas tolerantes pós-boot, backoff progressivo e fallback automático com scan BLE ativo (`BluetoothLEAdvertisementWatcher`).
- **Instalação e Distribuição:** `install.exe` (auto-contido com payloads `RCDATA`, publicado automaticamente em `dist/install.exe` para execução via `i.bat`, escopo por usuário em `%LocalAppData%\AltUlanziDial`, atalhos no Menu Iniciar, registro em *Aplicativos Instalados*, detecção/confirmação de atualização com foco inicial no botão **Atualizar**) e `uninstall.exe` nativos.

---

## Histórico de Solicitações e Waves
- **[Wave 1 | v1.0.0–v1.0.2]:** Implementação base em C++20 Win32 (`AltUlanziDial.exe`, `install.exe`, `uninstall.exe`, `alt_ulanzi_tests.exe`), integração dos ícones oficiais de `visual-identity/` e correção de crash `0xC0000005` em Release (`-O3`).
- **[Wave 2 | v1.0.3]:** Alterada a ativação do menu da traybar para clique com o botão esquerdo do mouse.
- **[Wave 3 | v1.0.4]:** Adicionada detecção de versão anterior no instalador com pergunta de confirmação para atualizar (preservando pasta, autostart e `config.ini`).
- **[Wave 4 | v1.0.5]:** Refinada a detecção do clique esquerdo na traybar (`WM_LBUTTONUP` / `NIN_SELECT`).
- **[Wave 5 | v1.0.6]:** Adicionada abertura do menu da traybar também no botão direito do mouse.
- **[Wave 6 | v1.0.7]:** Removida ação do clique esquerdo na traybar; menu abre apenas com o botão direito.
- **[Wave 7 | v1.0.8]:** Foco inicial no botão **Atualizar** em modo atualização, menu da traybar ancorado fora da barra de tarefas, colunas `ID` (`"Descrição (ID)"`) e `Custom Name`, suporte a `WM_DPICHANGED` na janela de configurações e confirmação de ausência da opção "modo de compatibilidade" no instalador.
- **[Wave 8 | v1.0.9]:** Adicionada opção **About** no menu da traybar e implementada `AboutWindow` (`src/app/about_window.h/.cpp`) seguindo `visual-identity/about.jpeg`.
- **[Wave 9 | v1.0.10]:** Definidos nome (`Alt-UlanziDial`) e autor (`by Bored-AI-2103`) na janela *About*.
- **[2026-12-29 | Consolidação & Wave 10 concluída - v1.0.11]:** Pausa autorizada no processo de waves para corrigir todas as 10 divergências identificadas entre código, waves e `agents.md`: estabilização BLE pós-reset (`0x1971`, `IGattSession`, retentativas, backoff e scan `BluetoothLEAdvertisementWatcher`), `AdjustWindowRectExForDpi` e `WM_DPICHANGED` em todas as janelas, detecção de taskbar por monitor na traybar, padronização global de `Alt-UlanziDial` e `Bored-AI-2103`, timestamp dinâmico de build na `AboutWindow`, geração automática de `dist/install.exe` para `i.bat` e sincronização integral da documentação lowercase (`prd.md`, `modules.md`, `changelog.md`, `readme.md`, `software-definitions.md`). Wave 11 aberta em `waves/wave11.md`.
