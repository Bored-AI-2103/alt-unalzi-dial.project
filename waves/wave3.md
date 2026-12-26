# Wave 3 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.4`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Instalador — Detecção e confirmação de atualização]** Quando o instalador (`install.exe`) encontrar uma versão anterior já instalada, perguntar ao usuário se deseja atualizar a instalação existente.
   - `src/common/win_utils.h/.cpp` (v1.1): centralizada `detect_existing_installation()` e `has_existing_installation_at()` (DRY).
   - `src/uninstaller/uninstall_main.cpp` (v1.1): reutilização de `detect_existing_installation()`.
   - `src/installer/install_main.cpp` (v1.1): pergunta de confirmação ao detectar versão anterior (exibindo versão e pasta), modo de atualização preservando pasta/autostart/`config.ini` e checagem extra caso o usuário escolha outra pasta já contendo o app.
   - `tests/test_core.cpp` (v1.1): cobertura unitária para detecção de instalação existente.
   - Versão atualizada para `1.0.4` em `app_constants.h`, `app.rc`, `installer.rc.in` e `CMakeLists.txt`.
