# Wave 10 — AltUlanziDial (Em Aberto)

**Status:** Em aberto — aguardando pedidos e comando explícito de execução.

---

## Pedidos Registrados
1. **[BLE — Reconexão pós-reset do Windows, mudança de endereço MAC e estabilidade de conexão]** Corrigir o problema em que, após reset/reinicialização do Windows, o Ulanzi Dial não é mais encontrado no endereço anterior e fica alternando entre *Connected* e *Not connected* nos Dispositivos do Windows:
   - Consultar diretamente o serviço GATT proprietário do Dial (`00001971-0000-1000-8000-00805f9b34fb`) priorizando cache (`BluetoothCacheMode_Cached` com fallback `Uncached`), sem varrer o serviço HID (`0x1812`) do Windows.
   - Manter a sessão estável via `IGattSession` (`MaintainConnection = true`) e adicionar retentativas tolerantes no handshake inicial (`CCCD` / primeiro heartbeat) logo após o boot/reconexão, evitando fechar o `BluetoothLEDevice` em falhas transitórias de criptografia BLE.
   - Evitar o loop agressivo de 2 s que força *Connected* ↔ *Not connected* (aplicar backoff progressivo e limpeza suave).
   - Melhorar a descoberta de endereço: testar todos os candidatos `BTHLE\DEV_*` compatíveis e incluir fallback com `BluetoothLEAdvertisementWatcher` (scan BLE ativo, como no `ulanzi_dial.py`) quando o endereço pareado não responder, detectando mudança de endereço MAC do Dial e orientando/atualizando o status na UI.
