# Wave 10 — Alt-UlanziDial (Concluída)

**Status:** Concluída (`v1.0.11` — executada durante consolidação geral autorizada pelo usuário)  
**Data:** 2026-12-29

---

## Pedidos e Divergências Corrigidos
1. **[Concluído] [BLE — Reconexão pós-reset, mudança de MAC e fim da oscilação Connected/Not connected]**
   - `src/app/ble_client.h` (v1.1) e `src/app/ble_client.cpp` (v1.2): consulta direta ao serviço `00001971-0000-1000-8000-00805f9b34fb` priorizando cache (sem tocar no serviço HID `0x1812`), `IGattSession` (`MaintainConnection = true`), retentativas tolerantes no `CCCD` e heartbeat pós-boot, backoff progressivo (`2.5 s` → `12 s`), listagem multi-candidato `find_paired_dial_addresses()` e fallback de scan BLE ativo com `BluetoothLEAdvertisementWatcher`.
2. **[Concluído] [Consolidação das divergências de código, UI, build e documentação]**
   - DPI multi-monitor com `AdjustWindowRectExForDpi` e `GetDpiForWindow` em todas as janelas (`ConfigWindow`, `AboutWindow`, `InstallerWindow`, `UninstallerWindow`).
   - Posicionamento do menu da traybar por monitor (`rcWork` vs `rcMonitor`).
   - Padronização global de `Alt-UlanziDial` e autor/publisher `Bored-AI-2103`.
   - `AboutWindow`: item de menu `"About"`, tecla `Enter` (`DM_GETDEFID`), histórico completo de todas as waves e timestamp dinâmico de build (`resources/gen_build_timestamp.cmake`).
   - Publicação automática de `dist/install.exe` no `CMakeLists.txt` para compatibilidade imediata com `i.bat`.
   - Sincronização de `prd.md`, `modules.md`, `changelog.md`, `readme.md` e `software-definitions.md`.
