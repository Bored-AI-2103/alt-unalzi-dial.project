# Wave 8 — AltUlanziDial (Concluída)

**Status:** Concluída (`v1.0.9`)  
**Data:** 2026-12-26

---

## Pedidos Registrados e Executados
1. **[Concluído] [Traybar — Opção 'About...' no menu]** Adicionada a opção **About...** (`kCmdTrayAbout`) em `src/app/tray_icon.h/.cpp` (v1.5) e conectada em `src/app/main.cpp` (v1.5) para abrir a `AboutWindow`.
2. **[Concluído] [About Window — Padrão `visual-identity/about.jpeg`]** Criada `src/app/about_window.h/.cpp` (v1.0) seguindo o padrão visual de `visual-identity/about.jpeg`:
   - Card superior azul-claro com borda sutil e ícone 64px (`ulanzi-dial-app.ico`).
   - Título, autor/descrição, versão (`1.0.9`) + timestamp automático de compilação (`dd-mm-yyyy hh:mm:ss`).
   - Caixa de texto monoespaçada com barra de rolagem listando o *Histórico de Atualizações (mais recentes primeiro)*.
   - Botão **OK** estilizado e suporte a `WM_DPICHANGED`.
   - Versão atualizada para `1.0.9` em `app_constants.h`, `app.rc`, `installer.rc.in` e `CMakeLists.txt`.
