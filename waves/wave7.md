# Wave 7 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.8`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Instalador — Foco no botão Atualizar]** Em `src/installer/install_main.cpp` (v1.2), quando o instalador abre em modo de atualização (`is_update_`), `SetFocus(btn_install_)` posiciona o foco inicial sobre o botão **Atualizar**.
2. **[Concluído] [Traybar — Posicionamento do menu sem cobrir a barra de tarefas]** Em `src/app/tray_icon.cpp` (v1.4), `show_context_menu` usa `GetMonitorInfoW` (`rcWork`) e `SHAppBarMessage(ABM_GETTASKBARPOS)` para ancorar o menu na borda da área de trabalho, evitando sobreposição à barra de tarefas.
3. **[Concluído] [Configuração — Colunas ID e Custom Name]** Em `src/app/config_window.cpp` (v1.1), a coluna `ID` exibe `"Descrição (ID)"` (ex.: `"Superior Esquerda (0x01)"`) e a coluna de rótulo editável foi renomeada para `"Custom Name"`.
4. **[Concluído] [Configuração — Suporte a mudança de monitor / DPI (`WM_DPICHANGED`)]** Em `src/app/config_window.h/.cpp` (v1.1) e `src/app/hotkey_control.h/.cpp` (v1.1), implementado tratamento de `WM_DPICHANGED` com recriação de fontes e reposicionamento/redimensionamento proporcional de todos os controles.
5. **[Concluído / Já ausente] [Instalador — Remoção da opção "Modo de Compatibilidade"]** Verificado em `src/installer/install_main.cpp` que não existe nenhuma opção de "modo de compatibilidade" no instalador.
