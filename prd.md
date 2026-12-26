# PRD — AltUlanziDial (C++ Win32)

## 1. Visão Geral
O **AltUlanziDial** é uma aplicação nativa para Windows escrita em **C++ (Win32)** que substitui o software proprietário *Ulanzi Studio* para controlar o dispositivo **Ulanzi D100H (Dial)** via Bluetooth Low Energy (BLE). O aplicativo executa discretamente na bandeja do sistema (*system tray*), mantém comunicação contínua com o Dial utilizando o protocolo validado em `ulanzi_dial.py` e permite ao usuário mapear cada botão (toque curto e toque longo) e o botão giratório para atalhos de teclado, funções de mídia e ações do Windows, contando com instalador (`install.exe`) e desinstalador (`uninstall.exe`) nativos.

---

## 2. Problema
O *Ulanzi Studio* oficial é pesado, intrusivo e rígido na personalização das ações do Ulanzi D100H. Embora já exista um protótipo funcional em Python (`ulanzi_dial.py`), ele depende de ambiente Python/bibliotecas (`bleak`, `pynput`), exige execução via terminal, não possui interface gráfica para remapeamento dinâmico, não roda na bandeja do sistema e não possui instalador/desinstalador amigável para uso diário no Windows.

---

## 3. Objetivos e Métricas de Sucesso
- **Objetivo 1 — Independência e leveza nativa:** Substituir o script Python por um executável C++ Win32 nativo sem runtime externo (Python/.NET).
  - *Métrica:* Binário nativo funcional iniciando em < 500 ms e consumindo < 15 MB de RAM em execução contínua.
- **Objetivo 2 — Paridade total de protocolo com `ulanzi_dial.py`:** Comunicar via BLE GATT (`0xFD00`/`0xFD01`) com criptografia TEA, heartbeat de 1 s e detecção de toque curto/longo para todos os 10 comandos do Dial (`0x01`–`0x0A`), além de reconexão automática.
  - *Métrica:* 100% dos testes unitários de TEA, parsing de frames e máquina de estados de toque curto/longo aprovados com vetores idênticos ao `ulanzi_dial.py`.
- **Objetivo 3 — Configuração intuitiva e persistente:** Permitir configurar rótulos, atalhos de teclado, funções de mídia e ações do sistema via interface Win32 acessível pela traybar.
  - *Métrica:* Alterações salvas passam a valer imediatamente sem reiniciar o aplicativo e persistem após reinicialização.
- **Objetivo 4 — Instalação limpa por usuário:** Disponibilizar `install.exe` e `uninstall.exe` nativos sem necessidade de elevação UAC.
  - *Métrica:* Instalação, atalho no Menu Iniciar, entrada em *Aplicativos Instalados*, autostart opcional e remoção completa funcionando sem erros e sem deixar processos órfãos.

---

## 4. Fora de Escopo (Non-Goals)
- Pareamento Bluetooth inicial (o usuário continua pareando o Ulanzi Dial uma única vez pelas Configurações de Bluetooth do Windows).
- Suporte a outros sistemas operacionais (Linux/macOS) ou outros modelos de hardware fora do protocolo Ulanzi D100H.
- Macros complexas multi-etapas com atrasos/scripts ou múltiplos perfis por aplicativo ativo.
- Customização visual avançada de ícones OLED/display.

---

## 5. Histórias de Usuário
- **Como usuário do Ulanzi Dial**, quero que o AltUlanziDial rode silenciosamente na bandeja do sistema com um ícone identificável, para que não ocupe espaço na barra de tarefas.
- **Como usuário**, quero clicar com o botão direito no ícone da traybar e escolher **Configurar** ou **Sair**, para gerenciar meus atalhos ou encerrar o app rapidamente.
- **Como usuário**, quero ver todos os botões e direções do botão giratório listados com rótulos editáveis e configurar **Toque Curto** e **Toque Longo** (com tempo configurável) escolhendo tanto **atalhos de teclado capturados ao vivo** quanto **funções de mídia/sistema do Windows** (Volume +, Volume -, Mudo, Play/Pause, Próxima, Anterior, Parar, Bloquear Tela), para adaptar o Dial ao meu fluxo de trabalho.
- **Como usuário**, quero que o app reconecte automaticamente ao Dial quando ele sair de standby ou voltar ao alcance Bluetooth, sem precisar reiniciar o programa.
- **Como usuário**, quero instalar e desinstalar o AltUlanziDial com `install.exe` e `uninstall.exe` sem precisar de permissão de administrador, podendo escolher se o app inicia com o Windows.

---

## 6. Requisitos Funcionais

### RF01 — Protocolo BLE e Criptografia TEA
- Descobrir automaticamente o Ulanzi Dial pareado no Windows via SetupAPI (`BTHLE\DEV_...` filtrando por `Ulanzi`/`D100H`/`Kehwin`), com fallback opcional por endereço manual salvo na configuração ou scan BLE.
- Conectar ao dispositivo via WinRT BLE (`Windows.Devices.Bluetooth.BluetoothLEDevice`), testando os modos de endereço conforme `ulanzi_dial.py`.
- Assinar notificações na característica `0000fd00-0000-1000-8000-00805f9b34fb` e enviar heartbeat criptografado (`06 01 23 00 01`) a cada `1000 ms` com confirmação (`WriteWithResponse`) na característica `0000fd01-0000-1000-8000-00805f9b34fb`.
- Implementar cifra/decifra TEA (32 rodadas, `DELTA = 0x9E3779B9`, chave `CABAA5CA6D8A2ABCBA9E5ACACA8BB89B`, 2 blocos de 64 bits + 4 bytes zero no frame enviado).
- Reconectar automaticamente em caso de desconexão, perda de heartbeat ou standby do Dial e liberar os recursos corretamente ao encerrar.

### RF02 — Mapeamento de Comandos e Detecção Curto/Longo
- Suportar os 10 IDs de comando do Dial (`0x01`–`0x0A`) com padrões iniciais idênticos ao `ulanzi_dial.py`.
- Toque curto e toque longo configuráveis para `0x01`–`0x06` e `0x08` (tempo padrão `600 ms`); ação imediata para `0x07`, `0x09` e `0x0A`.

### RF03 — Execução de Ações no Windows
- Atalhos de teclado via `SendInput`, funções de mídia (`Volume +`, `Volume -`, `Mudo`, `Play/Pause`, `Parar`, `Próxima`, `Anterior`) via `SendInput` e `Bloquear Tela` via `LockWorkStation()`.

### RF04 — Bandeja do Sistema (System Tray)
- Instância única (Mutex), ícone customizado multi-resolução, tooltip com status BLE, menu com **Configurar** e **Sair**, duplo clique para configurar e tratamento de `TaskbarCreated`.

### RF05 — Janela de Configuração
- Listagem dos 10 comandos com rótulos editáveis, captura de atalho ao vivo + seletor de funções de mídia/sistema para Toque Curto e Toque Longo, tempo de toque longo, autostart com Windows, status BLE + botão Reconectar, Restaurar Padrões, Salvar e Fechar.

### RF06 — Instalador (`install.exe`) e Desinstalador (`uninstall.exe`)
- `install.exe` Win32 C++ auto-contido (embute `AltUlanziDial.exe` e `uninstall.exe`), instalação em `%LocalAppData%\AltUlanziDial`, atalho no Menu Iniciar, entrada em `HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\AltUlanziDial` e autostart opcional.
- `uninstall.exe` Win32 C++ com confirmação, opção para remover configurações salvas, encerramento seguro do app ativo e auto-exclusão limpa.

---

## 7. Requisitos Não-Funcionais
- Windows 10 (1809+) e Windows 11 (x64), C++20, MinGW-W64 com linkagem estática da runtime C++, execução `asInvoker` (sem UAC), DPI Awareness (`PerMonitorV2`), thread BLE dedicada e thread-safety.

---

## 8. Arquitetura Técnica
- `src/common/`: módulos reutilizáveis compartilhados entre app, instalador, desinstalador e testes (`app_constants`, `win_utils`, `tea_protocol`, `action_model`, `long_press_detector`).
- `src/app/`: `ble_client`, `action_executor`, `tray_icon`, `hotkey_control`, `config_window`, `main`.
- `src/installer/`: `install_main`.
- `src/uninstaller/`: `uninstall_main`.
- `visual-identity/`: ativos oficiais de identidade visual (`ulanzi-dial-app.ico` e `ulanzi-dial-tray.ico`).
- `resources/`: `app.manifest`, `app.rc`, `installer.rc.in`, `no_default_manifest.specs`.
- `tests/`: `test_core.cpp` (CTest).

---

## 9. Questões em Aberto
Nenhuma pendência aberta — requisitos validados pelo usuário.

---

## 10. Cronograma e Marcos
1. Base, CMake, recursos e módulos `src/common/` + testes unitários.
2. Camada BLE (SetupAPI + WinRT GATT ABI) e executor de ações Win32.
3. Interface Win32 (System Tray + Janela de Configuração com captura de atalhos).
4. Instalador (`install.exe`) e Desinstalador (`uninstall.exe`) nativos.
5. Build final, validação completa e atualização da documentação.
