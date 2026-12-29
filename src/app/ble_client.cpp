/*
================================================================================
 NOME DO ARQUIVO : ble_client.cpp
 DESCRIÇÃO       : Implementação do cliente BLE GATT via WinRT COM ABI,
                   descoberta SetupAPI multi-candidato e scan ativo via
                   BluetoothLEAdvertisementWatcher para o Ulanzi D100H (Dial),
                   espelhando python/ulanzi_dial.py.
 SAÍDA DE DADOS  : Eventos DialEvent decifrados via TEA e notificações de status.
 SAÍDA DE ERROS  : Retentativas tolerantes pós-boot, backoff progressivo e
                   detecção de troca de endereço MAC aleatório do Dial.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com SetupAPI, WinRT BluetoothLEDevice/GATT, heartbeat
          de 1 s e reconexão automática.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Corrigido crash 0xC0000005 em Release (-O3): movidas interfaces WinRT
          ABI para namespace com external linkage e posse do HANDLE em
          AsyncWaitHandler.
          Linhas afetadas: 83-135, 224-294.
 [v1.2] - Acesso direto ao serviço GATT 0x1971 priorizando cache (sem tocar no
          serviço HID 0x1812), IGattSession com MaintainConnection=true,
          retentativas tolerantes no CCCD/heartbeat pós-boot, backoff
          progressivo e fallback de scan BluetoothLEAdvertisementWatcher.
          Linhas afetadas: 35-105, 450-980.
================================================================================
*/

#include "ble_client.h"

#include "app_constants.h"

#include <windows.h>
#include <devguid.h>
#include <setupapi.h>
#include <roapi.h>
#include <robuffer.h>
#include <winstring.h>
// Contorno para colisão conhecida no header MinGW-w64 entre IReference<BYTE> e IReference<boolean>
#define ____FIReference_1_boolean_INTERFACE_DEFINED__
#include <windows.foundation.h>
#include <windows.foundation.collections.h>
#include <windows.storage.streams.h>
#include <windows.devices.bluetooth.h>
#include <windows.devices.bluetooth.advertisement.h>
#include <windows.devices.bluetooth.genericattributeprofile.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <vector>

namespace altulanzi {

// Interfaces WinRT padrão do Windows 10 (1703+) não expandidas nos headers MinGW.
// IMPORTANTE: devem ter external linkage (fora de namespace anônimo) para impedir
// que o GCC (-fdevirtualize em -O2/-O3) elimine chamadas virtuais por ausência de
// subclasses concretas nesta unidade de tradução.
namespace winrt_abi {

inline constexpr IID kIidIBluetoothLEDeviceStatics2 = {
    0x5F12C06B, 0x3BAC, 0x43E8, {0xAD, 0x16, 0x56, 0x32, 0x71, 0xBD, 0x41, 0xC2}};

struct IBluetoothLEDeviceStatics2Abi : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelectorFromPairingState(
        boolean pairingState, HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelectorFromConnectionStatus(
        ABI::Windows::Devices::Bluetooth::BluetoothConnectionStatus connectionStatus,
        HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelectorFromDeviceName(
        HSTRING deviceName, HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelectorFromBluetoothAddress(
        UINT64 bluetoothAddress, HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE
    GetDeviceSelectorFromBluetoothAddressWithBluetoothAddressType(
        UINT64 bluetoothAddress,
        ABI::Windows::Devices::Bluetooth::BluetoothAddressType bluetoothAddressType,
        HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceSelectorFromAppearance(
        IInspectable* appearance, HSTRING* deviceSelector) = 0;
    virtual HRESULT STDMETHODCALLTYPE FromBluetoothAddressWithBluetoothAddressTypeAsync(
        UINT64 bluetoothAddress,
        ABI::Windows::Devices::Bluetooth::BluetoothAddressType bluetoothAddressType,
        ABI::Windows::Foundation::IAsyncOperation<
            ABI::Windows::Devices::Bluetooth::BluetoothLEDevice*>** operation) = 0;
};

inline constexpr IID kIidIBluetoothLEDevice3 = {
    0xAEE9E493, 0x44AC, 0x40DC, {0xAF, 0x33, 0xB2, 0xC1, 0x3C, 0x01, 0xCA, 0x46}};

struct IBluetoothLEDevice3Abi : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_DeviceAccessInformation(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE RequestAccessAsync(IInspectable** operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGattServicesAsync(
        ABI::Windows::Foundation::IAsyncOperation<
            ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceServicesResult*>**
            operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGattServicesWithCacheModeAsync(
        ABI::Windows::Devices::Bluetooth::BluetoothCacheMode cacheMode,
        ABI::Windows::Foundation::IAsyncOperation<
            ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceServicesResult*>**
            operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGattServicesForUuidAsync(
        GUID serviceUuid,
        ABI::Windows::Foundation::IAsyncOperation<
            ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceServicesResult*>**
            operation) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetGattServicesForUuidWithCacheModeAsync(
        GUID serviceUuid,
        ABI::Windows::Devices::Bluetooth::BluetoothCacheMode cacheMode,
        ABI::Windows::Foundation::IAsyncOperation<
            ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceServicesResult*>**
            operation) = 0;
};

}  // namespace winrt_abi

namespace {

using winrt_abi::IBluetoothLEDevice3Abi;
using winrt_abi::IBluetoothLEDeviceStatics2Abi;
using winrt_abi::kIidIBluetoothLEDevice3;
using winrt_abi::kIidIBluetoothLEDeviceStatics2;

using ABI::Windows::Devices::Bluetooth::BluetoothAddressType;
using ABI::Windows::Devices::Bluetooth::BluetoothAddressType_Public;
using ABI::Windows::Devices::Bluetooth::BluetoothAddressType_Random;
using ABI::Windows::Devices::Bluetooth::BluetoothCacheMode;
using ABI::Windows::Devices::Bluetooth::BluetoothCacheMode_Cached;
using ABI::Windows::Devices::Bluetooth::BluetoothCacheMode_Uncached;
using ABI::Windows::Devices::Bluetooth::BluetoothConnectionStatus;
using ABI::Windows::Devices::Bluetooth::BluetoothConnectionStatus_Disconnected;
using ABI::Windows::Devices::Bluetooth::BluetoothLEDevice;
using ABI::Windows::Devices::Bluetooth::IBluetoothLEDevice;
using ABI::Windows::Devices::Bluetooth::IBluetoothLEDeviceStatics;
using ABI::Windows::Devices::Bluetooth::Advertisement::BluetoothLEAdvertisementReceivedEventArgs;
using ABI::Windows::Devices::Bluetooth::Advertisement::BluetoothLEAdvertisementWatcher;
using ABI::Windows::Devices::Bluetooth::Advertisement::BluetoothLEScanningMode_Active;
using ABI::Windows::Devices::Bluetooth::Advertisement::IBluetoothLEAdvertisement;
using ABI::Windows::Devices::Bluetooth::Advertisement::
    IBluetoothLEAdvertisementReceivedEventArgs;
using ABI::Windows::Devices::Bluetooth::Advertisement::IBluetoothLEAdvertisementWatcher;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristic;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCharacteristicsResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::
    GattClientCharacteristicConfigurationDescriptorValue_None;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::
    GattClientCharacteristicConfigurationDescriptorValue_Notify;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCommunicationStatus;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattCommunicationStatus_Success;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceService;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattDeviceServicesResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattOpenStatus;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::
    GattSharingMode_SharedReadAndWrite;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattValueChangedEventArgs;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattWriteOption_WriteWithResponse;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattCharacteristic;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattCharacteristicsResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceService;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceService3;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceServicesResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattSession;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattValueChangedEventArgs;
using ABI::Windows::Foundation::IAsyncOperation;
using ABI::Windows::Foundation::IAsyncOperationCompletedHandler;
using ABI::Windows::Foundation::IClosable;
using ABI::Windows::Foundation::ITypedEventHandler;
using ABI::Windows::Foundation::Collections::IVector;
using ABI::Windows::Foundation::Collections::IVectorView;
using ABI::Windows::Storage::Streams::IBuffer;
using ABI::Windows::Storage::Streams::IBufferFactory;

// UUIDs do serviço e características GATT do Ulanzi D100H (python/ulanzi_dial.py)
// SERVICE_UUID = 00001971-0000-1000-8000-00805f9b34fb
// WRITE_UUID   = 0000fd01-0000-1000-8000-00805f9b34fb
// NOTIFY_UUID  = 0000fd00-0000-1000-8000-00805f9b34fb
// HID_UUID     = 00001812-0000-1000-8000-00805f9b34fb (reservado pelo Windows, nunca tocar)
constexpr GUID kUlanziServiceUuid = {
    0x00001971, 0x0000, 0x1000, {0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB}};
constexpr GUID kHidServiceUuid = {
    0x00001812, 0x0000, 0x1000, {0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB}};
constexpr GUID kWriteCharUuid = {
    0x0000FD01, 0x0000, 0x1000, {0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB}};
constexpr GUID kNotifyCharUuid = {
    0x0000FD00, 0x0000, 0x1000, {0x80, 0x00, 0x00, 0x80, 0x5F, 0x9B, 0x34, 0xFB}};

// Ponteiro inteligente COM minimalista sem dependência de WRL/ATL
template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { reset(); }

    ComPtr(const ComPtr& other) : ptr_(other.ptr_) {
        if (ptr_) ptr_->AddRef();
    }
    ComPtr& operator=(const ComPtr& other) {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            if (ptr_) ptr_->AddRef();
        }
        return *this;
    }
    ComPtr(ComPtr&& other) noexcept : ptr_(other.ptr_) { other.ptr_ = nullptr; }
    ComPtr& operator=(ComPtr&& other) noexcept {
        if (this != &other) {
            reset();
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }

    void reset() {
        if (ptr_) {
            ptr_->Release();
            ptr_ = nullptr;
        }
    }

    T* get() const { return ptr_; }
    T* operator->() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

    T** put() {
        reset();
        return &ptr_;
    }

    void** put_void() {
        reset();
        return reinterpret_cast<void**>(&ptr_);
    }

private:
    T* ptr_ = nullptr;
};

class ScopedHString {
public:
    explicit ScopedHString(const wchar_t* str) {
        WindowsCreateString(str, static_cast<UINT32>(wcslen(str)), &hstr_);
    }
    ~ScopedHString() {
        if (hstr_) WindowsDeleteString(hstr_);
    }
    ScopedHString(const ScopedHString&) = delete;
    ScopedHString& operator=(const ScopedHString&) = delete;

    HSTRING get() const { return hstr_; }

private:
    HSTRING hstr_ = nullptr;
};

// Handler genérico para aguardar IAsyncOperation<T> de forma interruptível.
// Possui o próprio HANDLE de evento para permanecer seguro mesmo após timeout/cancelamento.
template <typename T>
class AsyncWaitHandler final : public IAsyncOperationCompletedHandler<T> {
public:
    AsyncWaitHandler() : event_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
    ~AsyncWaitHandler() {
        if (event_) CloseHandle(event_);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IAgileObject) ||
            IsEqualIID(riid, __uuidof(IAsyncOperationCompletedHandler<T>))) {
            *ppv = static_cast<IAsyncOperationCompletedHandler<T>*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG c = --ref_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE Invoke(IAsyncOperation<T>*, AsyncStatus status) override {
        status_.store(status, std::memory_order_release);
        if (event_) SetEvent(event_);
        return S_OK;
    }

    HANDLE event() const { return event_; }
    AsyncStatus status() const { return status_.load(std::memory_order_acquire); }

private:
    std::atomic<ULONG> ref_{1};
    std::atomic<AsyncStatus> status_{Started};
    HANDLE event_ = nullptr;
};

template <typename T, typename TOut>
bool await_async_operation(
    IAsyncOperation<T>* op,
    HANDLE stop_event,
    HANDLE cancel_event,
    DWORD timeout_ms,
    TOut* out_result) {
    if (!op) return false;

    auto* handler = new AsyncWaitHandler<T>();
    if (!handler->event()) {
        handler->Release();
        return false;
    }

    HRESULT hr = op->put_Completed(handler);
    if (FAILED(hr)) {
        handler->Release();
        return false;
    }

    HANDLE handles[3] = {handler->event(), stop_event, cancel_event};
    const DWORD count = cancel_event ? 3u : 2u;
    const DWORD wait_rc = WaitForMultipleObjects(count, handles, FALSE, timeout_ms);

    bool ok = false;
    if (wait_rc == WAIT_OBJECT_0 && handler->status() == Completed) {
        ok = SUCCEEDED(op->GetResults(out_result));
    } else {
        ComPtr<IAsyncInfo> info;
        if (SUCCEEDED(op->QueryInterface(__uuidof(IAsyncInfo), info.put_void())) && info) {
            info->Cancel();
        }
    }

    handler->Release();
    return ok;
}

template <typename TSender, typename TArgs, typename TSenderAbi, typename TArgsAbi>
class LambdaTypedEventHandler final : public ITypedEventHandler<TSender, TArgs> {
public:
    using HandlerIface = ITypedEventHandler<TSender, TArgs>;
    using Fn = std::function<void(TSenderAbi, TArgsAbi)>;
    explicit LambdaTypedEventHandler(Fn fn) : fn_(std::move(fn)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IAgileObject) ||
            IsEqualIID(riid, __uuidof(HandlerIface))) {
            *ppv = static_cast<HandlerIface*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG c = --ref_;
        if (c == 0) delete this;
        return c;
    }

    HRESULT STDMETHODCALLTYPE Invoke(TSenderAbi sender, TArgsAbi args) override {
        if (fn_) fn_(sender, args);
        return S_OK;
    }

private:
    std::atomic<ULONG> ref_{1};
    Fn fn_;
};

ComPtr<IBuffer> create_winrt_buffer(std::span<const uint8_t> data) {
    ScopedHString cls(RuntimeClass_Windows_Storage_Streams_Buffer);
    ComPtr<IBufferFactory> factory;
    if (FAILED(RoGetActivationFactory(cls.get(), __uuidof(IBufferFactory), factory.put_void())) ||
        !factory) {
        return {};
    }

    ComPtr<IBuffer> buffer;
    if (FAILED(factory->Create(static_cast<UINT32>(data.size()), buffer.put())) || !buffer) {
        return {};
    }

    ComPtr<Windows::Storage::Streams::IBufferByteAccess> access;
    if (FAILED(buffer->QueryInterface(
            __uuidof(Windows::Storage::Streams::IBufferByteAccess), access.put_void())) ||
        !access) {
        return {};
    }

    byte* raw = nullptr;
    if (FAILED(access->Buffer(&raw)) || !raw) {
        return {};
    }

    std::memcpy(raw, data.data(), data.size());
    if (FAILED(buffer->put_Length(static_cast<UINT32>(data.size())))) {
        return {};
    }
    return buffer;
}

std::vector<uint8_t> read_winrt_buffer(IBuffer* buffer) {
    if (!buffer) return {};
    UINT32 len = 0;
    if (FAILED(buffer->get_Length(&len)) || len == 0) {
        return {};
    }

    ComPtr<Windows::Storage::Streams::IBufferByteAccess> access;
    if (FAILED(buffer->QueryInterface(
            __uuidof(Windows::Storage::Streams::IBufferByteAccess), access.put_void())) ||
        !access) {
        return {};
    }

    byte* raw = nullptr;
    if (FAILED(access->Buffer(&raw)) || !raw) {
        return {};
    }

    return std::vector<uint8_t>(raw, raw + len);
}

void close_winrt_object(IInspectable* obj) {
    if (!obj) return;
    ComPtr<IClosable> closable;
    if (SUCCEEDED(obj->QueryInterface(__uuidof(IClosable), closable.put_void())) && closable) {
        closable->Close();
    }
}

std::wstring to_lower_copy(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return s;
}

bool contains_any(const std::wstring& hay, std::initializer_list<const wchar_t*> needles) {
    for (const wchar_t* n : needles) {
        if (hay.find(n) != std::wstring::npos) {
            return true;
        }
    }
    return false;
}

std::optional<uint64_t> extract_bthle_dev_mac(const std::wstring& instance_id) {
    std::wstring upper = instance_id;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towupper(ch));
    });

    const std::wstring marker = L"BTHLE\\DEV_";
    const size_t pos = upper.find(marker);
    if (pos == std::wstring::npos) {
        return std::nullopt;
    }
    const size_t hex_start = pos + marker.size();
    if (hex_start + 12 > upper.size()) {
        return std::nullopt;
    }
    return parse_mac_address(upper.substr(hex_start, 12));
}

void append_unique(std::vector<uint64_t>& vec, uint64_t addr) {
    if (std::find(vec.begin(), vec.end(), addr) == vec.end()) {
        vec.push_back(addr);
    }
}

}  // namespace

std::optional<uint64_t> parse_mac_address(const std::wstring& text) {
    std::wstring hex;
    hex.reserve(12);
    for (wchar_t ch : text) {
        if ((ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'F') ||
            (ch >= L'a' && ch <= L'f')) {
            hex.push_back(ch);
        } else if (ch == L':' || ch == L'-' || ch == L' ') {
            continue;
        } else {
            return std::nullopt;
        }
    }
    if (hex.size() != 12) {
        return std::nullopt;
    }
    uint64_t value = 0;
    for (wchar_t ch : hex) {
        value <<= 4;
        if (ch >= L'0' && ch <= L'9') {
            value |= static_cast<uint64_t>(ch - L'0');
        } else if (ch >= L'A' && ch <= L'F') {
            value |= static_cast<uint64_t>(ch - L'A' + 10);
        } else {
            value |= static_cast<uint64_t>(ch - L'a' + 10);
        }
    }
    return value;
}

std::wstring format_mac_address(uint64_t address) {
    wchar_t buf[24] = {};
    swprintf(
        buf, 24, L"%02X:%02X:%02X:%02X:%02X:%02X",
        static_cast<unsigned>((address >> 40) & 0xFFu),
        static_cast<unsigned>((address >> 32) & 0xFFu),
        static_cast<unsigned>((address >> 24) & 0xFFu),
        static_cast<unsigned>((address >> 16) & 0xFFu),
        static_cast<unsigned>((address >> 8) & 0xFFu),
        static_cast<unsigned>(address & 0xFFu));
    return buf;
}

std::vector<uint64_t> find_paired_dial_addresses() {
    HDEVINFO dev_info =
        SetupDiGetClassDevsW(&GUID_DEVCLASS_BLUETOOTH, nullptr, nullptr, DIGCF_PRESENT);
    if (dev_info == INVALID_HANDLE_VALUE) {
        return {};
    }

    std::vector<uint64_t> preferred;
    std::vector<uint64_t> fallback_dial;

    SP_DEVINFO_DATA dev_data{};
    dev_data.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(dev_info, i, &dev_data); ++i) {
        wchar_t friendly[256] = {};
        DWORD reg_type = 0;
        if (!SetupDiGetDeviceRegistryPropertyW(
                dev_info, &dev_data, SPDRP_FRIENDLYNAME, &reg_type,
                reinterpret_cast<PBYTE>(friendly), sizeof(friendly), nullptr)) {
            continue;
        }

        wchar_t instance_id[512] = {};
        if (!SetupDiGetDeviceInstanceIdW(dev_info, &dev_data, instance_id, 512, nullptr)) {
            continue;
        }

        const auto mac = extract_bthle_dev_mac(instance_id);
        if (!mac.has_value()) {
            continue;
        }

        const std::wstring lower_name = to_lower_copy(friendly);
        if (contains_any(lower_name, {L"ulanzi", L"d100h", L"kehwin"})) {
            append_unique(preferred, *mac);
        } else if (lower_name.find(L"dial") != std::wstring::npos) {
            append_unique(fallback_dial, *mac);
        }
    }

    SetupDiDestroyDeviceInfoList(dev_info);

    for (uint64_t addr : fallback_dial) {
        append_unique(preferred, addr);
    }
    return preferred;
}

std::optional<uint64_t> find_paired_dial_address() {
    const auto all = find_paired_dial_addresses();
    if (all.empty()) {
        return std::nullopt;
    }
    return all.front();
}

BleDialClient::BleDialClient() {
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    reconnect_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    status_.state = BleConnectionState::Disconnected;
    status_.message = L"Desconectado";
}

BleDialClient::~BleDialClient() {
    stop();
    if (stop_event_) CloseHandle(static_cast<HANDLE>(stop_event_));
    if (reconnect_event_) CloseHandle(static_cast<HANDLE>(reconnect_event_));
}

void BleDialClient::set_event_callback(EventCallback cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    on_event_ = std::move(cb);
}

void BleDialClient::set_status_callback(StatusCallback cb) {
    std::lock_guard<std::mutex> lock(mutex_);
    on_status_ = std::move(cb);
}

void BleDialClient::set_manual_mac_address(const std::wstring& mac) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        manual_mac_ = mac;
    }
    request_reconnect();
}

void BleDialClient::start() {
    if (running_.exchange(true)) {
        return;
    }
    ResetEvent(static_cast<HANDLE>(stop_event_));
    ResetEvent(static_cast<HANDLE>(reconnect_event_));
    worker_ = std::thread(&BleDialClient::worker_loop, this);
}

void BleDialClient::stop() {
    if (!running_.exchange(false)) {
        return;
    }
    if (stop_event_) {
        SetEvent(static_cast<HANDLE>(stop_event_));
    }
    if (worker_.joinable()) {
        worker_.join();
    }
    update_status(BleConnectionState::Disconnected, L"", L"Encerrado");
}

void BleDialClient::request_reconnect() {
    if (reconnect_event_) {
        SetEvent(static_cast<HANDLE>(reconnect_event_));
    }
}

BleStatusInfo BleDialClient::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

void BleDialClient::update_status(
    BleConnectionState state, const std::wstring& mac, const std::wstring& msg) {
    StatusCallback cb;
    BleStatusInfo info{state, mac, msg};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_ = info;
        cb = on_status_;
    }
    if (cb) {
        cb(info);
    }
}

std::optional<uint64_t> BleDialClient::scan_advertising_dial(unsigned long timeout_ms) {
    ScopedHString cls(
        RuntimeClass_Windows_Devices_Bluetooth_Advertisement_BluetoothLEAdvertisementWatcher);
    ComPtr<IInspectable> insp;
    if (FAILED(RoActivateInstance(cls.get(), insp.put())) || !insp) {
        return std::nullopt;
    }

    ComPtr<IBluetoothLEAdvertisementWatcher> watcher;
    if (FAILED(insp->QueryInterface(
            __uuidof(IBluetoothLEAdvertisementWatcher), watcher.put_void())) ||
        !watcher) {
        return std::nullopt;
    }

    watcher->put_ScanningMode(BluetoothLEScanningMode_Active);

    HANDLE found_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!found_event) {
        return std::nullopt;
    }

    std::mutex scan_mtx;
    std::optional<uint64_t> exact_match;
    std::optional<uint64_t> fallback_match;

    EventRegistrationToken rx_token{};
    auto* rx_handler = new LambdaTypedEventHandler<
        BluetoothLEAdvertisementWatcher*, BluetoothLEAdvertisementReceivedEventArgs*,
        IBluetoothLEAdvertisementWatcher*, IBluetoothLEAdvertisementReceivedEventArgs*>(
        [&](IBluetoothLEAdvertisementWatcher*, IBluetoothLEAdvertisementReceivedEventArgs* args) {
            if (!args) return;
            UINT64 addr = 0;
            if (FAILED(args->get_BluetoothAddress(&addr)) || addr == 0) return;

            ComPtr<IBluetoothLEAdvertisement> adv;
            if (FAILED(args->get_Advertisement(adv.put())) || !adv) return;

            bool is_primary = false;
            bool is_secondary = false;

            HSTRING raw_name = nullptr;
            if (SUCCEEDED(adv->get_LocalName(&raw_name)) && raw_name) {
                UINT32 len = 0;
                const wchar_t* buf = WindowsGetStringRawBuffer(raw_name, &len);
                if (buf && len > 0) {
                    const std::wstring lower = to_lower_copy(std::wstring(buf, len));
                    if (contains_any(lower, {L"ulanzi", L"d100h", L"kehwin"})) {
                        is_primary = true;
                    } else if (lower.find(L"dial") != std::wstring::npos) {
                        is_secondary = true;
                    }
                }
                WindowsDeleteString(raw_name);
            }

            if (!is_primary) {
                ComPtr<IVector<GUID>> uuids;
                if (SUCCEEDED(adv->get_ServiceUuids(uuids.put())) && uuids) {
                    UINT32 count = 0;
                    uuids->get_Size(&count);
                    for (UINT32 i = 0; i < count; ++i) {
                        GUID g{};
                        if (SUCCEEDED(uuids->GetAt(i, &g)) && IsEqualGUID(g, kUlanziServiceUuid)) {
                            is_primary = true;
                            break;
                        }
                    }
                }
            }

            if (is_primary) {
                {
                    std::lock_guard<std::mutex> lock(scan_mtx);
                    exact_match = addr;
                }
                SetEvent(found_event);
            } else if (is_secondary) {
                std::lock_guard<std::mutex> lock(scan_mtx);
                if (!fallback_match.has_value()) {
                    fallback_match = addr;
                }
            }
        });

    const bool registered = SUCCEEDED(watcher->add_Received(rx_handler, &rx_token));
    rx_handler->Release();

    if (!registered || FAILED(watcher->Start())) {
        if (registered) watcher->remove_Received(rx_token);
        CloseHandle(found_event);
        return std::nullopt;
    }

    HANDLE handles[3] = {
        found_event,
        static_cast<HANDLE>(stop_event_),
        static_cast<HANDLE>(reconnect_event_)};
    WaitForMultipleObjects(3, handles, FALSE, timeout_ms);

    watcher->Stop();
    watcher->remove_Received(rx_token);
    CloseHandle(found_event);

    std::lock_guard<std::mutex> lock(scan_mtx);
    return exact_match.has_value() ? exact_match : fallback_match;
}

void BleDialClient::worker_loop() {
    const HRESULT ro_hr = RoInitialize(RO_INIT_MULTITHREADED);
    const bool ro_inited = SUCCEEDED(ro_hr);

    HANDLE stop_h = static_cast<HANDLE>(stop_event_);
    HANDLE reconnect_h = static_cast<HANDLE>(reconnect_event_);
    HANDLE wait_handles[2] = {stop_h, reconnect_h};

    uint32_t consecutive_failures = 0;

    while (running_.load(std::memory_order_acquire)) {
        std::wstring manual;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            manual = manual_mac_;
        }

        std::vector<uint64_t> candidates;
        if (!manual.empty()) {
            if (const auto parsed = parse_mac_address(manual); parsed.has_value()) {
                candidates.push_back(*parsed);
            }
        } else {
            candidates = find_paired_dial_addresses();
        }

        // Fallback por scan BLE ativo (equivalente ao BleakScanner.discover de ulanzi_dial.py)
        // quando não há endereço pareado OU quando o endereço pareado falhou repetidamente
        // (ex.: o Dial trocou de endereço MAC aleatório após reset/standby/novo pareamento).
        std::optional<uint64_t> scanned_new_mac;
        if (manual.empty() && (candidates.empty() || consecutive_failures >= 2)) {
            update_status(
                BleConnectionState::Searching, L"",
                L"Buscando sinal BLE do Ulanzi Dial...");
            if (const auto adv_addr = scan_advertising_dial(3500); adv_addr.has_value()) {
                if (std::find(candidates.begin(), candidates.end(), *adv_addr) ==
                    candidates.end()) {
                    scanned_new_mac = *adv_addr;
                    candidates.insert(candidates.begin(), *adv_addr);
                }
            }
        }

        if (candidates.empty()) {
            update_status(
                BleConnectionState::Searching, L"",
                L"Procurando Ulanzi Dial pareado no Bluetooth...");
            const DWORD rc = WaitForMultipleObjects(2, wait_handles, FALSE, 3500);
            if (rc == WAIT_OBJECT_0) break;
            if (rc == WAIT_OBJECT_0 + 1) consecutive_failures = 0;
            continue;
        }

        bool connected_in_round = false;
        std::wstring last_mac_str;

        for (uint64_t addr : candidates) {
            if (!running_.load(std::memory_order_acquire)) break;

            last_mac_str = format_mac_address(addr);
            update_status(
                BleConnectionState::Connecting, last_mac_str,
                L"Conectando em " + last_mac_str + L"...");

            bool connected_once = false;
            run_session(addr, connected_once);

            if (connected_once) {
                connected_in_round = true;
                consecutive_failures = 0;
                break;
            }
        }

        if (!running_.load(std::memory_order_acquire)) {
            break;
        }

        if (!connected_in_round) {
            ++consecutive_failures;
        }

        // Backoff progressivo suave para não causar oscilação Connected <-> Not connected no Windows
        DWORD backoff_ms = 2500;
        if (consecutive_failures == 2) backoff_ms = 5000;
        else if (consecutive_failures == 3) backoff_ms = 8000;
        else if (consecutive_failures >= 4) backoff_ms = 12000;

        if (scanned_new_mac.has_value() && !connected_in_round) {
            const std::wstring new_str = format_mac_address(*scanned_new_mac);
            update_status(
                BleConnectionState::Searching, new_str,
                L"Dial visto em novo MAC (" + new_str +
                    L") — remova e pareie novamente no Bluetooth do Windows");
        } else {
            update_status(
                BleConnectionState::Searching, last_mac_str,
                L"Aguardando Ulanzi Dial (" + last_mac_str + L")...");
        }

        const DWORD rc = WaitForMultipleObjects(2, wait_handles, FALSE, backoff_ms);
        if (rc == WAIT_OBJECT_0) {
            break;
        }
        if (rc == WAIT_OBJECT_0 + 1) {
            // Solicitação manual de reconexão: zera o backoff
            consecutive_failures = 0;
        }
    }

    if (ro_inited) {
        RoUninitialize();
    }
}

bool BleDialClient::run_session(uint64_t address, bool& out_connected_once) {
    out_connected_once = false;
    HANDLE stop_h = static_cast<HANDLE>(stop_event_);
    HANDLE reconnect_h = static_cast<HANDLE>(reconnect_event_);
    const std::wstring mac_str = format_mac_address(address);

    ScopedHString cls(RuntimeClass_Windows_Devices_Bluetooth_BluetoothLEDevice);
    ComPtr<IBluetoothLEDeviceStatics> statics;
    if (FAILED(RoGetActivationFactory(
            cls.get(), __uuidof(IBluetoothLEDeviceStatics), statics.put_void())) ||
        !statics) {
        return false;
    }

    ComPtr<IBluetoothLEDeviceStatics2Abi> statics2;
    statics->QueryInterface(kIidIBluetoothLEDeviceStatics2, statics2.put_void());

    // Tenta abrir o dispositivo pelos modos de endereço exatamente como python/ulanzi_dial.py
    auto try_open_device = [&](int mode) -> ComPtr<IBluetoothLEDevice> {
        ComPtr<IAsyncOperation<BluetoothLEDevice*>> op;
        HRESULT hr = E_FAIL;
        if (mode == 0) {
            hr = statics->FromBluetoothAddressAsync(address, op.put());
        } else if (statics2) {
            const BluetoothAddressType t =
                (mode == 1) ? BluetoothAddressType_Public : BluetoothAddressType_Random;
            hr = statics2->FromBluetoothAddressWithBluetoothAddressTypeAsync(address, t, op.put());
        }
        if (FAILED(hr) || !op) return {};

        ComPtr<IBluetoothLEDevice> dev;
        if (!await_async_operation(op.get(), stop_h, reconnect_h, 6000, dev.put())) {
            return {};
        }
        return dev;
    };

    // Extrai características 0xFD01 (write) e 0xFD00 (notify) de um serviço candidato,
    // priorizando cache para evitar tráfego GATT desnecessário pós-reset.
    auto extract_dial_chars = [&](IGattDeviceService* svc,
                                  ComPtr<IGattCharacteristic>& out_write,
                                  ComPtr<IGattCharacteristic>& out_notify) -> bool {
        GUID svc_uuid{};
        if (SUCCEEDED(svc->get_Uuid(&svc_uuid)) && IsEqualGUID(svc_uuid, kHidServiceUuid)) {
            return false;  // Nunca tocar no serviço HID gerenciado pelo kernel do Windows
        }

        ComPtr<IGattDeviceService3> svc3;
        if (FAILED(svc->QueryInterface(__uuidof(IGattDeviceService3), svc3.put_void())) || !svc3) {
            return false;
        }

        // Abre acesso compartilhado ao serviço GATT
        ComPtr<IAsyncOperation<GattOpenStatus>> open_op;
        if (SUCCEEDED(svc3->OpenAsync(GattSharingMode_SharedReadAndWrite, open_op.put())) &&
            open_op) {
            GattOpenStatus open_st{};
            await_async_operation(open_op.get(), stop_h, reconnect_h, 4000, &open_st);
        }

        for (BluetoothCacheMode cm : {BluetoothCacheMode_Cached, BluetoothCacheMode_Uncached}) {
            ComPtr<IAsyncOperation<GattCharacteristicsResult*>> ch_op;
            if (FAILED(svc3->GetCharacteristicsWithCacheModeAsync(cm, ch_op.put())) || !ch_op) {
                continue;
            }

            ComPtr<IGattCharacteristicsResult> ch_res;
            if (!await_async_operation(ch_op.get(), stop_h, reconnect_h, 5000, ch_res.put()) ||
                !ch_res) {
                continue;
            }

            GattCommunicationStatus ch_st = GattCommunicationStatus_Success;
            ComPtr<IVectorView<GattCharacteristic*>> chars;
            if (FAILED(ch_res->get_Status(&ch_st)) || ch_st != GattCommunicationStatus_Success ||
                FAILED(ch_res->get_Characteristics(chars.put())) || !chars) {
                continue;
            }

            UINT32 ch_count = 0;
            chars->get_Size(&ch_count);
            for (UINT32 ci = 0; ci < ch_count; ++ci) {
                ComPtr<IGattCharacteristic> ch;
                if (FAILED(chars->GetAt(ci, ch.put())) || !ch) continue;
                GUID uuid{};
                if (FAILED(ch->get_Uuid(&uuid))) continue;

                if (IsEqualGUID(uuid, kWriteCharUuid)) {
                    out_write = ch;
                } else if (IsEqualGUID(uuid, kNotifyCharUuid)) {
                    out_notify = ch;
                }
            }

            if (out_write && out_notify) {
                return true;
            }
        }
        return false;
    };

    ComPtr<IBluetoothLEDevice> device;
    ComPtr<IGattDeviceService> owner_service;
    ComPtr<IGattSession> gatt_session;
    ComPtr<IGattCharacteristic> write_char;
    ComPtr<IGattCharacteristic> notify_char;

    for (int mode = 0; mode < 3 && running_.load(std::memory_order_acquire); ++mode) {
        ComPtr<IBluetoothLEDevice> candidate = try_open_device(mode);
        if (!candidate) {
            continue;
        }

        ComPtr<IBluetoothLEDevice3Abi> dev3;
        candidate->QueryInterface(kIidIBluetoothLEDevice3, dev3.put_void());

        // 1) Busca diretamente o serviço 0x1971 (Cached primeiro -> Uncached fallback)
        if (dev3) {
            for (BluetoothCacheMode cm :
                 {BluetoothCacheMode_Cached, BluetoothCacheMode_Uncached}) {
                if (write_char && notify_char) break;

                ComPtr<IAsyncOperation<GattDeviceServicesResult*>> svc_op;
                if (FAILED(dev3->GetGattServicesForUuidWithCacheModeAsync(
                        kUlanziServiceUuid, cm, svc_op.put())) ||
                    !svc_op) {
                    continue;
                }

                ComPtr<IGattDeviceServicesResult> svc_res;
                if (!await_async_operation(
                        svc_op.get(), stop_h, reconnect_h, 6000, svc_res.put()) ||
                    !svc_res) {
                    continue;
                }

                GattCommunicationStatus st = GattCommunicationStatus_Success;
                ComPtr<IVectorView<GattDeviceService*>> services;
                if (FAILED(svc_res->get_Status(&st)) || st != GattCommunicationStatus_Success ||
                    FAILED(svc_res->get_Services(services.put())) || !services) {
                    continue;
                }

                UINT32 svc_count = 0;
                services->get_Size(&svc_count);
                for (UINT32 si = 0; si < svc_count; ++si) {
                    ComPtr<IGattDeviceService> svc;
                    if (FAILED(services->GetAt(si, svc.put())) || !svc) continue;
                    if (extract_dial_chars(svc.get(), write_char, notify_char)) {
                        owner_service = svc;
                        break;
                    }
                }
            }
        }

        // 2) Fallback: lista serviços em cache ignorando 0x1812 (HID)
        if ((!write_char || !notify_char) && dev3) {
            ComPtr<IAsyncOperation<GattDeviceServicesResult*>> all_op;
            if (SUCCEEDED(dev3->GetGattServicesAsync(all_op.put())) && all_op) {
                ComPtr<IGattDeviceServicesResult> all_res;
                if (await_async_operation(
                        all_op.get(), stop_h, reconnect_h, 6000, all_res.put()) &&
                    all_res) {
                    GattCommunicationStatus st = GattCommunicationStatus_Success;
                    ComPtr<IVectorView<GattDeviceService*>> services;
                    if (SUCCEEDED(all_res->get_Status(&st)) &&
                        st == GattCommunicationStatus_Success &&
                        SUCCEEDED(all_res->get_Services(services.put())) && services) {
                        UINT32 svc_count = 0;
                        services->get_Size(&svc_count);
                        for (UINT32 si = 0; si < svc_count; ++si) {
                            ComPtr<IGattDeviceService> svc;
                            if (FAILED(services->GetAt(si, svc.put())) || !svc) continue;
                            if (extract_dial_chars(svc.get(), write_char, notify_char)) {
                                owner_service = svc;
                                break;
                            }
                        }
                    }
                }
            }
        }

        if (write_char && notify_char) {
            device = std::move(candidate);
            break;
        }

        // Nota: NÃO chamamos IClosable::Close() no candidate durante falha de descoberta,
        // pois Close() derruba forçadamente o link BLE/HID do Windows causando o efeito
        // pisca-pisca Connected <-> Not connected nos Dispositivos do Windows.
        write_char.reset();
        notify_char.reset();
        owner_service.reset();
    }

    if (!device || !owner_service || !write_char || !notify_char) {
        return false;
    }

    // Ativa IGattSession.MaintainConnection = true para manter a conexão BLE estável
    {
        ComPtr<IGattDeviceService3> svc3;
        if (SUCCEEDED(owner_service->QueryInterface(
                __uuidof(IGattDeviceService3), svc3.put_void())) &&
            svc3) {
            if (SUCCEEDED(svc3->get_Session(gatt_session.put())) && gatt_session) {
                boolean can_maintain = FALSE;
                if (SUCCEEDED(gatt_session->get_CanMaintainConnection(&can_maintain)) &&
                    can_maintain) {
                    gatt_session->put_MaintainConnection(TRUE);
                }
            }
        }
    }

    HANDLE disconnected_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!disconnected_event) {
        return false;
    }

    // Monitora desconexão física do dispositivo BLE
    EventRegistrationToken conn_token{};
    auto* conn_handler =
        new LambdaTypedEventHandler<BluetoothLEDevice*, IInspectable*, IBluetoothLEDevice*, IInspectable*>(
            [disconnected_event](IBluetoothLEDevice* sender, IInspectable*) {
                if (!sender) return;
                BluetoothConnectionStatus st = BluetoothConnectionStatus_Disconnected;
                if (SUCCEEDED(sender->get_ConnectionStatus(&st)) &&
                    st == BluetoothConnectionStatus_Disconnected) {
                    SetEvent(disconnected_event);
                }
            });
    const bool has_conn_token =
        SUCCEEDED(device->add_ConnectionStatusChanged(conn_handler, &conn_token));
    conn_handler->Release();

    // Assina notificações da característica 0xFD00
    EventRegistrationToken notify_token{};
    auto* notify_handler = new LambdaTypedEventHandler<
        GattCharacteristic*, GattValueChangedEventArgs*, IGattCharacteristic*,
        IGattValueChangedEventArgs*>(
        [this](IGattCharacteristic*, IGattValueChangedEventArgs* args) {
            if (!args) return;
            ComPtr<IBuffer> buf;
            if (FAILED(args->get_CharacteristicValue(buf.put())) || !buf) return;
            const auto raw = read_winrt_buffer(buf.get());
            const auto plain = decrypt_frame(raw);
            if (!plain.has_value()) return;
            const auto ev = parse_dial_event(*plain);
            if (!ev.has_value()) return;

            EventCallback cb;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                cb = on_event_;
            }
            if (cb) {
                cb(*ev);
            }
        });
    const bool has_notify_token =
        SUCCEEDED(notify_char->add_ValueChanged(notify_handler, &notify_token));
    notify_handler->Release();

    bool cccd_enabled = false;
    HANDLE retry_handles[2] = {stop_h, reconnect_h};

    // Até 3 tentativas tolerantes no CCCD (aguarda estabilização SMP/LTK pós-boot do Windows)
    if (has_notify_token) {
        for (int attempt = 0; attempt < 3 && running_.load(std::memory_order_acquire); ++attempt) {
            ComPtr<IAsyncOperation<GattCommunicationStatus>> cccd_op;
            if (SUCCEEDED(notify_char->WriteClientCharacteristicConfigurationDescriptorAsync(
                    GattClientCharacteristicConfigurationDescriptorValue_Notify, cccd_op.put())) &&
                cccd_op) {
                GattCommunicationStatus cccd_status = GattCommunicationStatus_Success;
                if (await_async_operation(cccd_op.get(), stop_h, reconnect_h, 5000, &cccd_status) &&
                    cccd_status == GattCommunicationStatus_Success) {
                    cccd_enabled = true;
                    break;
                }
            }
            if (WaitForMultipleObjects(2, retry_handles, FALSE, 350) != WAIT_TIMEOUT) {
                break;
            }
        }
    }

    if (cccd_enabled) {
        out_connected_once = true;
        update_status(BleConnectionState::Connected, mac_str, L"Conectado (" + mac_str + L")");

        const auto hb_frame = build_heartbeat_frame();
        HANDLE wait_handles[3] = {stop_h, reconnect_h, disconnected_event};
        int consecutive_hb_errors = 0;

        while (running_.load(std::memory_order_acquire)) {
            ComPtr<IBuffer> hb_buf = create_winrt_buffer(hb_frame);
            if (!hb_buf) {
                break;
            }

            bool hb_sent = false;
            ComPtr<IAsyncOperation<GattCommunicationStatus>> wr_op;
            if (SUCCEEDED(write_char->WriteValueWithOptionAsync(
                    hb_buf.get(), GattWriteOption_WriteWithResponse, wr_op.put())) &&
                wr_op) {
                GattCommunicationStatus wr_status = GattCommunicationStatus_Success;
                if (await_async_operation(
                        wr_op.get(), stop_h, disconnected_event, 4000, &wr_status) &&
                    wr_status == GattCommunicationStatus_Success) {
                    hb_sent = true;
                }
            }

            if (hb_sent) {
                consecutive_hb_errors = 0;
            } else {
                ++consecutive_hb_errors;
                if (consecutive_hb_errors >= 3 ||
                    WaitForSingleObject(disconnected_event, 0) == WAIT_OBJECT_0) {
                    break;
                }
                if (WaitForMultipleObjects(3, wait_handles, FALSE, 300) != WAIT_TIMEOUT) {
                    break;
                }
                continue;
            }

            const DWORD rc = WaitForMultipleObjects(3, wait_handles, FALSE, kHeartbeatIntervalMs);
            if (rc != WAIT_TIMEOUT) {
                break;
            }
        }
    }

    // Limpeza ordenada da sessão GATT
    if (has_notify_token) {
        notify_char->remove_ValueChanged(notify_token);
    }
    const bool shutting_down = !running_.load(std::memory_order_acquire);
    if (shutting_down && cccd_enabled &&
        WaitForSingleObject(disconnected_event, 0) != WAIT_OBJECT_0) {
        ComPtr<IAsyncOperation<GattCommunicationStatus>> off_op;
        if (SUCCEEDED(notify_char->WriteClientCharacteristicConfigurationDescriptorAsync(
                GattClientCharacteristicConfigurationDescriptorValue_None, off_op.put())) &&
            off_op) {
            GattCommunicationStatus dummy = GattCommunicationStatus_Success;
            await_async_operation(off_op.get(), stop_h, nullptr, 1200, &dummy);
        }
    }
    if (has_conn_token) {
        device->remove_ConnectionStatusChanged(conn_token);
    }

    CloseHandle(disconnected_event);
    write_char.reset();
    notify_char.reset();

    if (shutting_down) {
        if (gatt_session) {
            gatt_session->put_MaintainConnection(FALSE);
            close_winrt_object(gatt_session.get());
        }
        close_winrt_object(owner_service.get());
        close_winrt_object(device.get());
    }

    gatt_session.reset();
    owner_service.reset();
    device.reset();

    return out_connected_once;
}

}  // namespace altulanzi
