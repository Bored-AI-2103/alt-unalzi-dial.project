/*
================================================================================
 NOME DO ARQUIVO : ble_client.h
 DESCRIÇÃO       : Cliente BLE GATT nativo (SetupAPI + WinRT ABI + BLE Scanner)
                   para descoberta, conexão estável (IGattSession), heartbeat
                   TEA e recebimento de eventos do Ulanzi D100H (Dial).
 SAÍDA DE DADOS  : Callbacks de DialEvent decodificados e atualizações de status.
 SAÍDA DE ERROS  : Reportadas via BleStatusInfo e tratadas com backoff e scan.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial do cliente BLE nativo em thread dedicada.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionada listagem multi-candidato find_paired_dial_addresses(),
          fallback com BluetoothLEAdvertisementWatcher, acesso direto ao serviço
          0x1971 com IGattSession (MaintainConnection), retentativas tolerantes
          e backoff progressivo para eliminar oscilação Connected/Not connected.
          Linhas afetadas: 38-98.
================================================================================
*/

#pragma once

#include "tea_protocol.h"

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace altulanzi {

enum class BleConnectionState {
    Disconnected,
    Searching,
    Connecting,
    Connected,
};

struct BleStatusInfo {
    BleConnectionState state = BleConnectionState::Disconnected;
    std::wstring mac_address;
    std::wstring message;
};

// Converte string MAC ("AA:BB:CC:DD:EE:FF" ou "AABBCCDDEEFF") para uint64_t.
std::optional<uint64_t> parse_mac_address(const std::wstring& text);

// Formata endereço Bluetooth uint64_t em "AA:BB:CC:DD:EE:FF".
std::wstring format_mac_address(uint64_t address);

// Lista todos os endereços candidatos de Ulanzi Dial pareados no Windows via SetupAPI.
std::vector<uint64_t> find_paired_dial_addresses();

// Retorna o endereço preferencial do Ulanzi Dial pareado no Windows (se houver).
std::optional<uint64_t> find_paired_dial_address();

class BleDialClient {
public:
    using EventCallback = std::function<void(DialEvent)>;
    using StatusCallback = std::function<void(const BleStatusInfo&)>;

    BleDialClient();
    ~BleDialClient();

    BleDialClient(const BleDialClient&) = delete;
    BleDialClient& operator=(const BleDialClient&) = delete;

    void set_event_callback(EventCallback cb);
    void set_status_callback(StatusCallback cb);

    // Define endereço MAC manual opcional (vazio = descoberta automática).
    void set_manual_mac_address(const std::wstring& mac);

    // Inicia a thread BLE com reconexão automática.
    void start();

    // Encerra a thread BLE e libera recursos GATT graciosamente.
    void stop();

    // Solicita tentativa imediata de reconexão (zera o backoff).
    void request_reconnect();

    // Obtém o snapshot atual de status.
    BleStatusInfo status() const;

private:
    void worker_loop();
    void update_status(BleConnectionState state, const std::wstring& mac, const std::wstring& msg);
    bool run_session(uint64_t address, bool& out_connected_once);
    std::optional<uint64_t> scan_advertising_dial(unsigned long timeout_ms);

    std::atomic<bool> running_{false};
    void* stop_event_ = nullptr;
    void* reconnect_event_ = nullptr;
    std::thread worker_;

    mutable std::mutex mutex_;
    EventCallback on_event_;
    StatusCallback on_status_;
    std::wstring manual_mac_;
    BleStatusInfo status_;
};

}  // namespace altulanzi
