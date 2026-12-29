# Software Definitions — AltUlanziDial

## Definição Base do Projeto
- **Produto:** `AltUlanziDial` — aplicação desktop Windows em **C++ (Win32)** para configurar os botões e o botão giratório do **Ulanzi D100H (Dial)**, baseada no protocolo validado em `ulanzi_dial.py`.
- **Execução:** Roda na bandeja do sistema (*traybar*) com ícone dedicado (`visual-identity/ulanzi-dial-tray.ico`).
- **Menu da traybar:** Abre ao clicar com o botão direito do mouse (ancorado fora da área da barra de tarefas), exibindo status BLE, **Configurar...** e **Sair** (e futura opção **About** na Wave 8).
- **Janela de Configuração:** Lista os 10 comandos do Dial (`0x01`–`0x0A`) com coluna `ID` (`"Descrição (ID)"`), `Custom Name` editável, captura de atalhos de teclado e seletor de funções de mídia/sistema do Windows para **Ação Curta / Giro** e **Ação Longa** (tempo configurável, padrão `600 ms`), além de MAC manual opcional, autostart com Windows e suporte a `WM_DPICHANGED`.
- **Instalação:** `install.exe` (auto-contido com payloads `RCDATA`, escopo por usuário em `%LocalAppData%\AltUlanziDial`, atalhos no Menu Iniciar, registro em *Aplicativos Instalados*, detecção/confirmação de atualização com foco no botão **Atualizar**) e `uninstall.exe` nativos.

---

## Histórico de Solicitações e Waves
- **[Wave 1 | v1.0.0–v1.0.2]:** Implementação base em C++20 Win32 (`AltUlanziDial.exe`, `install.exe`, `uninstall.exe`, `alt_ulanzi_tests.exe`), integração dos ícones oficiais de `visual-identity/` e correção de crash `0xC0000005` em Release (`-O3`).
- **[Wave 2 | v1.0.3]:** Alterada a ativação do menu da traybar para clique com o botão esquerdo do mouse.
- **[Wave 3 | v1.0.4]:** Adicionada detecção de versão anterior no instalador com pergunta de confirmação para atualizar (preservando pasta, autostart e `config.ini`).
- **[Wave 4 | v1.0.5]:** Refinada a detecção do clique esquerdo na traybar (`WM_LBUTTONUP` / `NIN_SELECT`).
- **[Wave 5 | v1.0.6]:** Adicionada abertura do menu da traybar também no botão direito do mouse.
- **[Wave 6 | v1.0.7]:** Removida ação do clique esquerdo na traybar; menu abre apenas com o botão direito.
- **[Wave 7 | v1.0.8]:** Foco inicial no botão **Atualizar** em modo atualização, menu da traybar ancorado fora da barra de tarefas, colunas `ID` (`"Descrição (ID)"`) e `Custom Name`, suporte a `WM_DPICHANGED` na janela de configurações e confirmação de ausência da opção "modo de compatibilidade" no instalador.
- **[Wave 8 #1 - Em aberto]:** Adicionar opção **About** no menu da traybar (seguindo padrão visual de `visual-identity/about.jpeg`).
- **[2026-12-26]:** Migrado registro oficial de definições de `software-definitions.txt` para `software-definitions.md`.
- **[Wave 8 #2 - Em aberto]:** Refazer/implementar a janela *About* seguindo o padrão de `visual-identity/about.jpeg` (aguardando arquivo `about.jpeg`).
- **[2026-12-26 | Wave 8 concluída - v1.0.9]:** Adicionada opção **About...** no menu da traybar e implementada `AboutWindow` (`src/app/about_window.h/.cpp`) seguindo `visual-identity/about.jpeg`. Wave 9 aberta em `waves/wave9.md`.
- **[Wave 9 #1 - Em aberto]:** Na tela *About*, definir nome da aplicação como `Alt-UlanziDial` e autor como `by Bored-AI-2103`.
- **[2026-12-26 | Wave 9 concluída - v1.0.10]:** Definidos nome (`Alt-UlanziDial`) e autor (`by Bored-AI-2103`) na janela *About* (`src/app/about_window.cpp` v1.1). Wave 10 aberta em `waves/wave10.md`.
- **[Wave 10 #1 - Em aberto]:** Corrigir falha de reconexão pós-reset do Windows, detecção quando o Dial muda de endereço BLE e oscilação *Connected* / *Not connected* nos Dispositivos do Windows (acesso direto ao serviço `0x1971`, `IGattSession` com `MaintainConnection`, retentativa de handshake pós-boot, backoff de reconexão e scan BLE `BluetoothLEAdvertisementWatcher` como fallback).
