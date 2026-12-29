# Alt-UlanziDial (C++ Win32)

Controlador nativo, leve e sem dependências externas para o **Ulanzi D100H (Dial)** no Windows 10/11, desenvolvido por **Bored-AI-2103** com base no protocolo BLE/TEA validado em `python/ulanzi_dial.py`.

---

## Recursos
- **Execução discreta na Traybar:** Ícone próprio (`visual-identity/ulanzi-dial-tray.ico`) na bandeja do sistema com tooltip de status BLE e menu (**Configurar...**, **About** e **Sair**) ativado ao clicar com o botão direito do mouse (ancorado fora da barra de tarefas em setups single e multi-monitor; clique esquerdo sem ação).
- **Remapeamento completo dos 10 comandos do Dial (`0x01`–`0x0A`):**
  - Coluna `ID` no formato `"Descrição (ID)"` e coluna **Custom Name** editável pelo usuário.
  - **Ação Curta / Giro** e **Ação Longa** configuráveis para os botões suportados (tempo padrão `600 ms`, ajustável entre `200` e `3000 ms`).
  - Captura ao vivo de atalhos de teclado (`Ctrl`/`Alt`/`Shift`/`Win` + tecla) ou seleção rápida de funções de mídia/sistema do Windows (**Volume +**, **Volume -**, **Mutar Áudio**, **Play/Pause**, **Parar**, **Próxima Faixa**, **Faixa Anterior**, **Bloquear Tela**).
- **BLE nativo estável com reconexão inteligente:** Conecta diretamente ao serviço `0x1971` com `IGattSession` (`MaintainConnection`), mantém heartbeat TEA a cada 1 s, aplica retentativas tolerantes pós-boot, backoff progressivo e fallback automático via scan BLE (`BluetoothLEAdvertisementWatcher`) quando o Dial troca de endereço MAC.
- **DPI Multi-Monitor (`PerMonitorV2`):** Todas as janelas (*Configurar*, *About*, *Instalador* e *Desinstalador*) reescalam fontes, controles e bordas (`AdjustWindowRectExForDpi`) ao alternar entre monitores.
- **Instalação e atualização limpas por usuário (sem UAC):** `dist/install.exe` (acionável também por `i.bat`) e `uninstall.exe` nativos em C++ Win32, com detecção de versão anterior (foco automático em **Atualizar**), atalhos no Menu Iniciar, registro em *Aplicativos Instalados* e autostart opcional com o Windows.

---

## Pré-requisitos de Uso
1. Windows 10 (1809+) ou Windows 11 (x64).
2. Parear o **Ulanzi D100H (Dial)** nas configurações de Bluetooth do Windows.
3. Fechar completamente o *Ulanzi Studio* oficial (para evitar conflito no canal GATT).

---

## Como Instalar e Desinstalar
- **Instalar / Atualizar:** Execute `i.bat` na raiz do projeto (ou diretamente `dist\install.exe`) e siga o assistente (instalação padrão em `%LocalAppData%\AltUlanziDial`). Caso já exista uma versão anterior instalada, o instalador pergunta se deseja atualizar preservando a pasta, o autostart e suas configurações salvas, abrindo com o foco direto no botão **Atualizar**.
  - Modo silencioso opcional: `install.exe /S` (aceita `/D=<pasta>`, `/NOSTARTMENU`, `/NOAUTOSTART`).
- **Desinstalar:** Use *Configurações → Aplicativos Instalados → Alt-UlanziDial* ou execute `uninstall.exe` na pasta instalada (ou pelo atalho do Menu Iniciar).
  - Modo silencioso opcional: `uninstall.exe /S` (adicione `/REMOVECONFIG` para apagar também `%AppData%\AltUlanziDial\config.ini`).

---

## Como Compilar (MinGW-W64 + CMake + Ninja)
```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Binários gerados em `build/` e publicados automaticamente em `dist/`:
- `dist/install.exe` — Instalador nativo auto-contido (pronto para uso com `i.bat`)
- `dist/AltUlanziDial.exe` — Aplicativo principal (traybar + configuração + About + BLE)
- `dist/uninstall.exe` — Desinstalador nativo
- `build/alt_ulanzi_tests.exe` — Suíte de testes unitários

---

## Mapeamento Padrão de Fábrica

| ID | Custom Name Padrão | Ação Curta / Giro | Ação Longa |
|----|--------------------|-------------------|------------|
| `Superior Esquerda (0x01)` | Superior Esquerda | Mídia: Faixa Anterior | *(Nenhuma)* |
| `Superior Meio (0x02)` | Superior Meio | Mídia: Play / Pause | Sistema: Bloquear Tela |
| `Superior Direita (0x03)` | Superior Direita | Mídia: Próxima Faixa | *(Nenhuma)* |
| `Lateral Esquerda Cima (0x04)` | Lateral Esquerda Cima | `Ctrl+V` | *(Nenhuma)* |
| `Lateral Direita Cima (0x05)` | Lateral Direita Cima | `Ctrl+Y` | *(Nenhuma)* |
| `Lateral Esquerda Baixo (0x06)` | Lateral Esquerda Baixo | `Ctrl+C` | *(Nenhuma)* |
| `Clique do Dial (0x07)` | Clique do Dial | Mídia: Mutar Áudio | *Não suportado* |
| `Lateral Direita Baixo (0x08)` | Lateral Direita Baixo | `Ctrl+Z` | *(Nenhuma)* |
| `Giro Anti-Horário (0x09)` | Giro Anti-Horário | Mídia: Volume - | *Não suportado* |
| `Giro Horário (0x0A)` | Giro Horário | Mídia: Volume + | *Não suportado* |
