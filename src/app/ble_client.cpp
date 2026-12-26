/*
================================================================================
 NOME DO ARQUIVO : ble_client.cpp
 DESCRIÇÃO       : Implementação do cliente BLE GATT via WinRT COM ABI e
                   descoberta de dispositivo pareado via SetupAPI para o
                   Ulanzi D100H (Dial), espelhando ulanzi_dial.py.
 SAÍDA DE DADOS  : Eventos DialEvent decifrados via TEA e notificações de status.
 SAÍDA DE ERROS  : Falhas de conexão/GATT disparam teardown limpo e reconexão.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com SetupAPI, WinRT BluetoothLEDevice/GATT, heartbeat
          de 1 s e reconexão automática.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Corrigido crash 0xC0000005 em Release (-O3): movidas interfaces WinRT
          ABI (IBluetoothLEDeviceStatics2Abi / IBluetoothLEDevice3Abi) para
          namespace com external linkage (evitando devirtualização indevida do
          GCC) e transferida posse do HANDLE de evento para AsyncWaitHandler.
          Linhas afetadas: 83-135, 224-294.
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
#include <windows.devices.bluetooth.genericattributeprofile.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cwctype>
#include <cstring>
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
using ABI::Windows::Devices::Bluetooth::BluetoothCacheMode_Uncached;
using ABI::Windows::Devices::Bluetooth::BluetoothConnectionStatus;
using ABI::Windows::Devices::Bluetooth::BluetoothConnectionStatus_Disconnected;
using ABI::Windows::Devices::Bluetooth::BluetoothLEDevice;
using ABI::Windows::Devices::Bluetooth::IBluetoothLEDevice;
using ABI::Windows::Devices::Bluetooth::IBluetoothLEDeviceStatics;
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
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattValueChangedEventArgs;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::GattWriteOption_WriteWithResponse;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattCharacteristic;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattCharacteristicsResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceService;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceService3;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattDeviceServicesResult;
using ABI::Windows::Devices::Bluetooth::GenericAttributeProfile::IGattValueChangedEventArgs;
using ABI::Windows::Foundation::IAsyncOperation;
using ABI::Windows::Foundation::IAsyncOperationCompletedHandler;
using ABI::Windows::Foundation::IClosable;
using ABI::Windows::Foundation::ITypedEventHandler;
using ABI::Windows::Foundation::Collections::IVectorView;
using ABI::Windows::Storage::Streams::IBuffer;
using ABI::Windows::Storage::Streams::IBufferFactory;

// UUIDs das características GATT do Ulanzi D100H (ulanzi_dial.py)
// WRITE_UUID  = 0000fd01-0000-1000-8000-00805f9b34fb
// NOTIFY_UUID = 0000fd00-0000-1000-8000-00805f9b34fb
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

    void attach(T* p) {
        reset();
        ptr_ = p;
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
    const std::wstring upper = [&]() {
        std::wstring s = instance_id;
        std::transform(s.begin(), s.end(), s.begin(), [](wchar_t ch) {
            return static_cast<wchar_t>(std::towupper(ch));
        });
        return s;
    }();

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

std::optional<uint64_t> find_paired_dial_address() {
    HDEVINFO dev_info =
        SetupDiGetClassDevsW(&GUID_DEVCLASS_BLUETOOTH, nullptr, nullptr, DIGCF_PRESENT);
    if (dev_info == INVALID_HANDLE_VALUE) {
        return std::nullopt;
    }

    std::optional<uint64_t> fallback_dial;
    std::optional<uint64_t> preferred;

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
            preferred = mac;
            break;
        }
        if (!fallback_dial.has_value() && lower_name.find(L"dial") != std::wstring::npos) {
            fallback_dial = mac;
        }
    }

    SetupDiDestroyDeviceInfoList(dev_info);
    return preferred.has_value() ? preferred : fallback_dial;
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

void BleDialClient::worker_loop() {
    const HRESULT ro_hr = RoInitialize(RO_INIT_MULTITHREADED);
    const bool ro_inited = SUCCEEDED(ro_hr);

    HANDLE stop_h = static_cast<HANDLE>(stop_event_);
    HANDLE reconnect_h = static_cast<HANDLE>(reconnect_event_);
    HANDLE wait_handles[2] = {stop_h, reconnect_h};

    while (running_.load(std::memory_order_acquire)) {
        std::wstring manual;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            manual = manual_mac_;
        }

        std::optional<uint64_t> target_addr;
        if (!manual.empty()) {
            target_addr = parse_mac_address(manual);
        }
        if (!target_addr.has_value()) {
            target_addr = find_paired_dial_address();
        }

        if (!target_addr.has_value()) {
            update_status(
                BleConnectionState::Searching, L"",
                L"Procurando Ulanzi Dial pareado no Bluetooth...");
            const DWORD rc = WaitForMultipleObjects(2, wait_handles, FALSE, 2500);
            if (rc == WAIT_OBJECT_0) break;
            continue;
        }

        const std::wstring mac_str = format_mac_address(*target_addr);
        update_status(BleConnectionState::Connecting, mac_str, L"Conectando em " + mac_str + L"...");

        run_session(*target_addr);

        if (!running_.load(std::memory_order_acquire)) {
            break;
        }

        update_status(
            BleConnectionState::Searching, mac_str,
            L"Desconectado — aguardando reconexão (" + mac_str + L")...");
        const DWORD rc = WaitForMultipleObjects(2, wait_handles, FALSE, 2000);
        if (rc == WAIT_OBJECT_0) {
            break;
        }
    }

    if (ro_inited) {
        RoUninitialize();
    }
}

bool BleDialClient::run_session(uint64_t address) {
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

    // Tenta os 3 modos de endereço exatamente como ulanzi_dial.py (auto, public, random)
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
        if (!await_async_operation(op.get(), stop_h, reconnect_h, 8000, dev.put())) {
            return {};
        }
        return dev;
    };

    ComPtr<IBluetoothLEDevice> device;
    ComPtr<IGattDeviceService> owner_service;
    ComPtr<IGattCharacteristic> write_char;
    ComPtr<IGattCharacteristic> notify_char;

    for (int mode = 0; mode < 3 && running_.load(std::memory_order_acquire); ++mode) {
        ComPtr<IBluetoothLEDevice> candidate = try_open_device(mode);
        if (!candidate) {
            continue;
        }

        // Lista serviços GATT (preferencialmente via IBluetoothLEDevice3 assíncrono)
        ComPtr<IVectorView<GattDeviceService*>> services;
        ComPtr<IBluetoothLEDevice3Abi> dev3;
        if (SUCCEEDED(candidate->QueryInterface(kIidIBluetoothLEDevice3, dev3.put_void())) && dev3) {
            ComPtr<IAsyncOperation<GattDeviceServicesResult*>> svc_op;
            if (SUCCEEDED(dev3->GetGattServicesWithCacheModeAsync(
                    BluetoothCacheMode_Uncached, svc_op.put())) &&
                svc_op) {
                ComPtr<IGattDeviceServicesResult> svc_res;
                if (await_async_operation(svc_op.get(), stop_h, reconnect_h, 8000, svc_res.put()) &&
                    svc_res) {
                    GattCommunicationStatus st = GattCommunicationStatus_Success;
                    if (SUCCEEDED(svc_res->get_Status(&st)) &&
                        st == GattCommunicationStatus_Success) {
                        svc_res->get_Services(services.put());
                    }
                }
            }
        }
        if (!services) {
            candidate->get_GattServices(services.put());
        }
        if (!services) {
            close_winrt_object(candidate.get());
            continue;
        }

        UINT32 svc_count = 0;
        services->get_Size(&svc_count);

        for (UINT32 si = 0; si < svc_count && (!write_char || !notify_char); ++si) {
            ComPtr<IGattDeviceService> svc;
            if (FAILED(services->GetAt(si, svc.put())) || !svc) continue;

            ComPtr<IGattDeviceService3> svc3;
            if (FAILED(svc->QueryInterface(__uuidof(IGattDeviceService3), svc3.put_void())) ||
                !svc3) {
                close_winrt_object(svc.get());
                continue;
            }

            ComPtr<IAsyncOperation<GattCharacteristicsResult*>> ch_op;
            if (FAILED(svc3->GetCharacteristicsWithCacheModeAsync(
                    BluetoothCacheMode_Uncached, ch_op.put())) ||
                !ch_op) {
                close_winrt_object(svc.get());
                continue;
            }

            ComPtr<IGattCharacteristicsResult> ch_res;
            if (!await_async_operation(ch_op.get(), stop_h, reconnect_h, 6000, ch_res.put()) ||
                !ch_res) {
                close_winrt_object(svc.get());
                continue;
            }

            GattCommunicationStatus ch_st = GattCommunicationStatus_Success;
            ComPtr<IVectorView<GattCharacteristic*>> chars;
            if (FAILED(ch_res->get_Status(&ch_st)) || ch_st != GattCommunicationStatus_Success ||
                FAILED(ch_res->get_Characteristics(chars.put())) || !chars) {
                close_winrt_object(svc.get());
                continue;
            }

            UINT32 ch_count = 0;
            chars->get_Size(&ch_count);
            bool used_service = false;

            for (UINT32 ci = 0; ci < ch_count; ++ci) {
                ComPtr<IGattCharacteristic> ch;
                if (FAILED(chars->GetAt(ci, ch.put())) || !ch) continue;
                GUID uuid{};
                if (FAILED(ch->get_Uuid(&uuid))) continue;

                if (IsEqualGUID(uuid, kWriteCharUuid)) {
                    write_char = ch;
                    used_service = true;
                } else if (IsEqualGUID(uuid, kNotifyCharUuid)) {
                    notify_char = ch;
                    used_service = true;
                }
            }

            if (used_service) {
                owner_service = svc;
            } else {
                close_winrt_object(svc.get());
            }
        }

        if (write_char && notify_char) {
            device = std::move(candidate);
            break;
        }

        write_char.reset();
        notify_char.reset();
        if (owner_service) {
            close_winrt_object(owner_service.get());
            owner_service.reset();
        }
        close_winrt_object(candidate.get());
    }

    if (!device || !write_char || !notify_char) {
        return false;
    }

    HANDLE disconnected_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!disconnected_event) {
        close_winrt_object(owner_service.get());
        close_winrt_object(device.get());
        return false;
    }

    // Monitora desconexão do dispositivo BLE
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
    const bool has_conn_token = SUCCEEDED(device->add_ConnectionStatusChanged(conn_handler, &conn_token));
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
    const bool has_notify_token = SUCCEEDED(notify_char->add_ValueChanged(notify_handler, &notify_token));
    notify_handler->Release();

    bool session_ok = false;
    bool cccd_enabled = false;

    if (has_notify_token) {
        ComPtr<IAsyncOperation<GattCommunicationStatus>> cccd_op;
        if (SUCCEEDED(notify_char->WriteClientCharacteristicConfigurationDescriptorAsync(
                GattClientCharacteristicConfigurationDescriptorValue_Notify, cccd_op.put())) &&
            cccd_op) {
            GattCommunicationStatus cccd_status = GattCommunicationStatus_Success;
            if (await_async_operation(cccd_op.get(), stop_h, reconnect_h, 6000, &cccd_status) &&
                cccd_status == GattCommunicationStatus_Success) {
                cccd_enabled = true;
            }
        }
    }

    if (cccd_enabled) {
        session_ok = true;
        update_status(BleConnectionState::Connected, mac_str, L"Conectado (" + mac_str + L")");

        const auto hb_frame = build_heartbeat_frame();
        HANDLE wait_handles[3] = {stop_h, reconnect_h, disconnected_event};

        while (running_.load(std::memory_order_acquire)) {
            ComPtr<IBuffer> hb_buf = create_winrt_buffer(hb_frame);
            if (!hb_buf) {
                break;
            }

            ComPtr<IAsyncOperation<GattCommunicationStatus>> wr_op;
            if (FAILED(write_char->WriteValueWithOptionAsync(
                    hb_buf.get(), GattWriteOption_WriteWithResponse, wr_op.put())) ||
                !wr_op) {
                break;
            }

            GattCommunicationStatus wr_status = GattCommunicationStatus_Success;
            if (!await_async_operation(wr_op.get(), stop_h, disconnected_event, 5000, &wr_status) ||
                wr_status != GattCommunicationStatus_Success) {
                break;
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
    if (cccd_enabled && WaitForSingleObject(disconnected_event, 0) != WAIT_OBJECT_0) {
        ComPtr<IAsyncOperation<GattCommunicationStatus>> off_op;
        if (SUCCEEDED(notify_char->WriteClientCharacteristicConfigurationDescriptorAsync(
                GattClientCharacteristicConfigurationDescriptorValue_None, off_op.put())) &&
            off_op) {
            GattCommunicationStatus dummy = GattCommunicationStatus_Success;
            await_async_operation(off_op.get(), stop_h, nullptr, 1500, &dummy);
        }
    }
    if (has_conn_token) {
        device->remove_ConnectionStatusChanged(conn_token);
    }

    CloseHandle(disconnected_event);
    write_char.reset();
    notify_char.reset();
    close_winrt_object(owner_service.get());
    owner_service.reset();
    close_winrt_object(device.get());
    device.reset();

    return session_ok;
}

}  // namespace altulanzi
