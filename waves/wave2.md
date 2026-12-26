# Wave 2 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.3`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Traybar — Menu no botão esquerdo]** Alterar a ativação do menu da aplicação na traybar para abrir ao clicar com o **botão esquerdo** do mouse no ícone da traybar.
   - `src/app/main.cpp` (v1.1): `kWmTrayCallback` atualizado para acionar `tray_.show_context_menu(...)` em `WM_LBUTTONUP`.
   - `src/app/tray_icon.cpp` (v1.2): `TrackPopupMenuEx` ajustado para `TPM_LEFTBUTTON | TPM_BOTTOMALIGN`.
   - Recompilados `build/AltUlanziDial.exe` e `build/install.exe` (payload `RCDATA` atualizado) e executada suíte CTest.
