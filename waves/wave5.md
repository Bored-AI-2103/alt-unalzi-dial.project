# Wave 5 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.6`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Traybar — Menu no botão direito]** O menu da aplicação na traybar deve abrir ao clicar com o **botão direito** do mouse no ícone (`WM_RBUTTONUP` / `WM_CONTEXTMENU`).
   - `src/app/main.cpp` (v1.3): `kWmTrayCallback` atualizado para abrir o menu em `WM_RBUTTONUP`, `WM_CONTEXTMENU`, `WM_LBUTTONUP` e `NIN_SELECT`.
   - `src/app/tray_icon.cpp` (v1.3): `TrackPopupMenuEx` atualizado com `TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN`.
   - Recompilados `build/AltUlanziDial.exe` e `build/install.exe` (payload `RCDATA` atualizado) e validada a suíte CTest.
