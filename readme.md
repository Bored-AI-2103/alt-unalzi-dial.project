# AltUlanziDial (C++ Win32)

Controlador nativo, leve e sem dependências externas para o **Ulanzi D100H (Dial)** no Windows 10/11, baseado no protocolo BLE/TEA validado em `ulanzi_dial.py`.

---

## Recursos
- **Execução discreta na Traybar:** Ícone próprio (`visual-identity/ulanzi-dial-tray.ico`) na bandeja do sistema com tooltip de status BLE e menu (**Configurar...**, **About...** e **Sair**) ativado ao clicar com o botão direito do mouse, além do ícone da aplicação (`visual-identity/ulanzi-dial-app.ico`) nos executáveis, janelas e atalhos.
- **Remapeamento completo dos 10 comandos do Dial (`0x01`–`0x0A`):**
  - Rótulos editáveis pelo usuário.
  - **Ação Curta** e **Ação Longa** configuráveis para os botões suportados (tempo padrão `600 ms`, ajustável entre `200` e `3000 ms`).
  - Captura ao vivo de atalhos de teclado (`Ctrl`/`Alt`/`Shift`/`Win` + tecla) ou seleção rápida de funções de mídia/sistema do Windows (**Volume +**, **Volume -**, **Mutar Áudio**, **Play/Pause**, **Parar**, **Próxima Faixa**, **Faixa Anterior**, **Bloquear Tela**).
- **BLE nativo com reconexão automática:** Descobre o Dial pareado no Windows sem subprocessos, mantém heartbeat TEA a cada 1 s e reconecta automaticamente ao sair de standby.
- **Instalação limpa por usuário (sem UAC):** `install.exe` auto-contido e `uninstall.exe` nativos em C++ Win32, com atalhos no Menu Iniciar, entrada em *Aplicativos Instalados* e autostart opcional com o Windows.

---

## Pré-requisitos de Uso
1. Windows 10 (1809+) ou Windows 11 (x64).
2. Parear o **Ulanzi D100H (Dial)** nas configurações de Bluetooth do Windows.
3. Fechar completamente o *Ulanzi Studio* oficial (para evitar conflito no canal GATT).

---

## Como Instalar e Desinstalar
- **Instalar / Atualizar:** Execute `build\install.exe` e siga o assistente (instalação padrão em `%LocalAppData%\AltUlanziDial`). Caso já exista uma versão anterior instalada, o instalador pergunta se deseja atualizar preservando a pasta, o autostart e suas configurações salvas.
  - Modo silencioso opcional: `install.exe /S` (aceita `/D=<pasta>`, `/NOSTARTMENU`, `/NOAUTOSTART`).
- **Desinstalar:** Use *Configurações → Aplicativos Instalados → AltUlanziDial* ou execute `uninstall.exe` na pasta instalada (ou pelo atalho do Menu Iniciar).
  - Modo silencioso opcional: `uninstall.exe /S` (adicione `/REMOVECONFIG` para apagar também `%AppData%\AltUlanziDial\config.ini`).

---

## Como Compilar (MinGW-W64 + CMake + Ninja)
```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Binários gerados em `build/`:
- `AltUlanziDial.exe` — Aplicativo principal (traybar + configuração + BLE)
- `uninstall.exe` — Desinstalador nativo
- `install.exe` — Instalador nativo auto-contido (embute `AltUlanziDial.exe` e `uninstall.exe`)
- `alt_ulanzi_tests.exe` — Suíte de testes unitários

---

## Mapeamento Padrão de Fábrica

| ID | Botão | Toque Curto | Toque Longo |
|----|-------|-------------|-------------|
| `0x01` | Superior Esquerda | Mídia: Faixa Anterior | *(Nenhuma)* |
| `0x02` | Superior Meio | Mídia: Play / Pause | Sistema: Bloquear Tela |
| `0x03` | Superior Direita | Mídia: Próxima Faixa | *(Nenhuma)* |
| `0x04` | Lateral Esquerda Cima | `Ctrl+V` | *(Nenhuma)* |
| `0x05` | Lateral Direita Cima | `Ctrl+Y` | *(Nenhuma)* |
| `0x06` | Lateral Esquerda Baixo | `Ctrl+C` | *(Nenhuma)* |
| `0x07` | Clique do Dial | Mídia: Mutar Áudio | *Não suportado* |
| `0x08` | Lateral Direita Baixo | `Ctrl+Z` | *(Nenhuma)* |
| `0x09` | Giro Anti-Horário | Mídia: Volume - | *Não suportado* |
| `0x0A` | Giro Horário | Mídia: Volume + | *Não suportado* |
