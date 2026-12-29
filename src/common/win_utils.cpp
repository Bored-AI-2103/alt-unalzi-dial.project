/*
================================================================================
 NOME DO ARQUIVO : win_utils.cpp
 DESCRIÇÃO       : Implementação dos utilitários Win32 compartilhados (UTF-8,
                   KnownFolders, Registry Run/Uninstall, atalhos .lnk e IPC).
 SAÍDA DE DADOS  : Entradas de Registro HKCU, atalhos .lnk e caminhos resolvidos.
 SAÍDA DE ERROS  : Retorno booleano seguro em falhas de APIs do sistema.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com utilitários Win32 compartilhados.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Implementadas has_existing_installation_at e
          detect_existing_installation (Wave 3).
          Linhas afetadas: 54-70, 217-252.
 [v1.2] - Adicionados get_dpi_for_window_or_system, compute_window_size_for_dpi
          (AdjustWindowRectExForDpi) e metadados Bored-AI-2103 no Uninstall.
          Linhas afetadas: 230-245, 330-385.
================================================================================
*/

#include "win_utils.h"

#include "app_constants.h"

#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <knownfolders.h>

#include <vector>

namespace altulanzi {

namespace {

std::filesystem::path get_known_folder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) && raw) {
        std::filesystem::path result(raw);
        CoTaskMemFree(raw);
        return result;
    }
    return {};
}

bool set_reg_sz(HKEY key, const wchar_t* name, const std::wstring& value) {
    const DWORD bytes = static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
    return RegSetValueExW(
               key,
               name,
               0,
               REG_SZ,
               reinterpret_cast<const BYTE*>(value.c_str()),
               bytes) == ERROR_SUCCESS;
}

bool set_reg_dword(HKEY key, const wchar_t* name, DWORD value) {
    return RegSetValueExW(
               key,
               name,
               0,
               REG_DWORD,
               reinterpret_cast<const BYTE*>(&value),
               sizeof(DWORD)) == ERROR_SUCCESS;
}

std::wstring query_reg_sz(HKEY key, const wchar_t* name) {
    DWORD type = 0;
    DWORD bytes = 0;
    if (RegQueryValueExW(key, name, nullptr, &type, nullptr, &bytes) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || bytes < sizeof(wchar_t)) {
        return {};
    }
    std::wstring buf(bytes / sizeof(wchar_t), L'\0');
    if (RegQueryValueExW(
            key, name, nullptr, &type, reinterpret_cast<BYTE*>(buf.data()), &bytes) !=
        ERROR_SUCCESS) {
        return {};
    }
    while (!buf.empty() && buf.back() == L'\0') {
        buf.pop_back();
    }
    return buf;
}

}  // namespace

std::wstring utf8_to_wide(std::string_view utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), needed);
    return out;
}

std::string wide_to_utf8(std::wstring_view wide) {
    if (wide.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

std::filesystem::path get_default_install_dir() {
    auto base = get_known_folder(FOLDERID_LocalAppData);
    if (base.empty()) {
        base = std::filesystem::current_path();
    }
    return base / kAppName;
}

std::filesystem::path get_config_dir() {
    auto base = get_known_folder(FOLDERID_RoamingAppData);
    if (base.empty()) {
        base = get_default_install_dir();
    }
    return base / kAppName;
}

std::filesystem::path get_config_file_path() {
    return get_config_dir() / kConfigFileName;
}

std::filesystem::path get_start_menu_dir() {
    auto base = get_known_folder(FOLDERID_Programs);
    if (base.empty()) {
        return {};
    }
    return base / kAppName;
}

std::filesystem::path get_current_exe_path() {
    std::vector<wchar_t> buf(MAX_PATH, L'\0');
    while (true) {
        const DWORD len = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
        if (len == 0) {
            return {};
        }
        if (len < buf.size() - 1) {
            return std::filesystem::path(std::wstring(buf.data(), len));
        }
        buf.resize(buf.size() * 2);
    }
}

bool is_autostart_enabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD size = 0;
    const LONG rc = RegQueryValueExW(key, kAppName, nullptr, &type, nullptr, &size);
    RegCloseKey(key);
    return rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ) && size > sizeof(wchar_t);
}

bool set_autostart_enabled(bool enabled, const std::filesystem::path& exe_path) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(
            HKEY_CURRENT_USER, kRunRegPath, 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS) {
        return false;
    }
    bool ok = false;
    if (enabled) {
        const std::wstring cmd = L"\"" + exe_path.wstring() + L"\"";
        ok = set_reg_sz(key, kAppName, cmd);
    } else {
        const LONG rc = RegDeleteValueW(key, kAppName);
        ok = (rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND);
    }
    RegCloseKey(key);
    return ok;
}

bool create_windows_shortcut(
    const std::filesystem::path& shortcut_path,
    const std::filesystem::path& target_path,
    const std::wstring& description,
    const std::filesystem::path& working_dir) {
    std::error_code ec;
    if (shortcut_path.has_parent_path()) {
        std::filesystem::create_directories(shortcut_path.parent_path(), ec);
    }

    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool should_uninit = SUCCEEDED(co_hr);

    IShellLinkW* link = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW,
        reinterpret_cast<void**>(&link));

    bool ok = false;
    if (SUCCEEDED(hr) && link) {
        link->SetPath(target_path.c_str());
        link->SetDescription(description.c_str());
        link->SetWorkingDirectory(working_dir.c_str());
        link->SetIconLocation(target_path.c_str(), 0);

        IPersistFile* pf = nullptr;
        hr = link->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pf));
        if (SUCCEEDED(hr) && pf) {
            hr = pf->Save(shortcut_path.c_str(), TRUE);
            ok = SUCCEEDED(hr);
            pf->Release();
        }
        link->Release();
    }

    if (should_uninit) {
        CoUninitialize();
    }
    return ok;
}

bool register_uninstall_entry(
    const std::filesystem::path& install_dir,
    const std::filesystem::path& app_exe_path,
    const std::filesystem::path& uninstall_exe_path) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(
            HKEY_CURRENT_USER, kUninstallRegPath, 0, nullptr, 0, KEY_WRITE, nullptr, &key,
            nullptr) != ERROR_SUCCESS) {
        return false;
    }

    bool ok = true;
    ok &= set_reg_sz(key, L"DisplayName", kAppDisplayName);
    ok &= set_reg_sz(key, L"DisplayVersion", kAppVersion);
    ok &= set_reg_sz(key, L"Publisher", kAppPublisher);
    ok &= set_reg_sz(key, L"URLInfoAbout", kAppGitUrl);
    ok &= set_reg_sz(key, L"InstallLocation", install_dir.wstring());
    ok &= set_reg_sz(key, L"DisplayIcon", app_exe_path.wstring() + L",0");
    ok &= set_reg_sz(key, L"UninstallString", L"\"" + uninstall_exe_path.wstring() + L"\"");
    ok &= set_reg_dword(key, L"NoModify", 1);
    ok &= set_reg_dword(key, L"NoRepair", 1);

    RegCloseKey(key);
    return ok;
}

bool unregister_uninstall_entry() {
    const LONG rc = RegDeleteTreeW(HKEY_CURRENT_USER, kUninstallRegPath);
    return rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
}

bool has_existing_installation_at(const std::filesystem::path& dir) {
    if (dir.empty()) return false;
    std::error_code ec;
    return std::filesystem::is_regular_file(dir / kAppExeName, ec);
}

std::optional<InstalledAppInfo> detect_existing_installation() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kUninstallRegPath, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        const std::wstring loc = query_reg_sz(key, L"InstallLocation");
        const std::wstring ver = query_reg_sz(key, L"DisplayVersion");
        RegCloseKey(key);

        if (!loc.empty()) {
            const std::filesystem::path dir(loc);
            if (has_existing_installation_at(dir)) {
                return InstalledAppInfo{dir, ver};
            }
        }
    }

    const auto def_dir = get_default_install_dir();
    if (has_existing_installation_at(def_dir)) {
        return InstalledAppInfo{def_dir, L""};
    }

    return std::nullopt;
}

bool stop_running_app_instance(unsigned long timeout_ms) {
    HWND hwnd = FindWindowW(kHiddenWindowClassName, nullptr);
    if (!hwnd) {
        return true;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    HANDLE proc = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr;

    const UINT msg = RegisterWindowMessageW(kShutdownMessageName);
    PostMessageW(hwnd, msg, 0, 0);

    bool exited = false;
    if (proc) {
        exited = (WaitForSingleObject(proc, timeout_ms) == WAIT_OBJECT_0);
        CloseHandle(proc);
    } else {
        const uint64_t deadline = monotonic_ms() + timeout_ms;
        while (monotonic_ms() < deadline) {
            if (!FindWindowW(kHiddenWindowClassName, nullptr)) {
                exited = true;
                break;
            }
            Sleep(50);
        }
    }
    return exited;
}

bool notify_running_app_show_config() {
    HWND hwnd = FindWindowW(kHiddenWindowClassName, nullptr);
    if (!hwnd) {
        return false;
    }
    const UINT msg = RegisterWindowMessageW(kShowConfigMessageName);
    PostMessageW(hwnd, msg, 0, 0);
    return true;
}

uint64_t monotonic_ms() {
    return GetTickCount64();
}

unsigned int get_dpi_for_window_or_system(void* hwnd) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    using GetDpiForSystemFn = UINT(WINAPI*)();

    static HMODULE user32 = GetModuleHandleW(L"user32.dll");
    static auto fn_win = user32
        ? reinterpret_cast<GetDpiForWindowFn>(
              reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")))
        : nullptr;
    static auto fn_sys = user32
        ? reinterpret_cast<GetDpiForSystemFn>(
              reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForSystem")))
        : nullptr;

    if (hwnd && fn_win) {
        const UINT d = fn_win(static_cast<HWND>(hwnd));
        if (d > 0) return d;
    }
    if (fn_sys) {
        const UINT d = fn_sys();
        if (d > 0) return d;
    }

    HDC hdc = GetDC(nullptr);
    unsigned int dpi = 96;
    if (hdc) {
        const int px = GetDeviceCaps(hdc, LOGPIXELSX);
        if (px > 0) dpi = static_cast<unsigned int>(px);
        ReleaseDC(nullptr, hdc);
    }
    return dpi;
}

void compute_window_size_for_dpi(
    int client_w_96,
    int client_h_96,
    unsigned long style,
    unsigned long ex_style,
    unsigned int dpi,
    int& out_win_w,
    int& out_win_h) {
    using AdjustForDpiFn = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
    static HMODULE user32 = GetModuleHandleW(L"user32.dll");
    static auto fn_adj = user32
        ? reinterpret_cast<AdjustForDpiFn>(
              reinterpret_cast<void*>(GetProcAddress(user32, "AdjustWindowRectExForDpi")))
        : nullptr;

    const unsigned int safe_dpi = dpi ? dpi : 96u;
    const int scaled_w = MulDiv(client_w_96, static_cast<int>(safe_dpi), 96);
    const int scaled_h = MulDiv(client_h_96, static_cast<int>(safe_dpi), 96);

    RECT rc{0, 0, scaled_w, scaled_h};
    if (!fn_adj || !fn_adj(&rc, style, FALSE, ex_style, safe_dpi)) {
        AdjustWindowRectEx(&rc, style, FALSE, ex_style);
    }
    out_win_w = rc.right - rc.left;
    out_win_h = rc.bottom - rc.top;
}

}  // namespace altulanzi
