# Wave 4 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.5`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Traybar — Menu no botão esquerdo]** O menu da aplicação na traybar deve abrir ao clicar com o **botão esquerdo** do mouse no ícone.
   - `src/app/main.cpp` (v1.2): refinado `kWmTrayCallback` para avaliar `LOWORD(lp)` (`WM_LBUTTONUP` e `NIN_SELECT`), garantindo abertura do menu no clique esquerdo do mouse e seleção na traybar.
   - Recompilados `build/AltUlanziDial.exe` e `build/install.exe` (com payload `RCDATA` atualizado) e validada a suíte de testes CTest.
