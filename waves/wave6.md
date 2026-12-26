# Wave 6 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.7`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Traybar — Botão esquerdo sem ação]** Ao clicar com o **botão esquerdo** do mouse no ícone da traybar, não fazer nada (o menu deve abrir somente com o botão direito).
   - `src/app/main.cpp` (v1.4): `kWmTrayCallback` atualizado para responder apenas a `WM_RBUTTONUP` e `WM_CONTEXTMENU`, sem ação no clique esquerdo.
   - Recompilados `build/AltUlanziDial.exe` e `build/install.exe` (payload `RCDATA` atualizado) e validada a suíte CTest.
