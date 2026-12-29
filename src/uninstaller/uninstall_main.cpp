/*
================================================================================
 NOME DO ARQUIVO : uninstall_main.cpp
 DESCRIÇÃO       : Desinstalador nativo C++ Win32 (uninstall.exe) do
                   Alt-UlanziDial. Encerra o processo em execução, remove chaves
                   de Registro, atalhos do Menu Iniciar, arquivos instalados,
                   configurações (opcional) e agenda auto-exclusão limpa.
 SAÍDA DE DADOS  : Remoção completa da instalação do usuário.
 SAÍDA DE ERROS  : Código de saída diferente de 0 em erro ou cancelamento.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial do desinstalador Win32 com auto-exclusão segura e /S.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Reutilizada detect_existing_installation() de win_utils.h para evitar
          duplicação na leitura da chave Uninstall (Wave 3).
          Linhas afetadas: 38-55.
 [v1.2] - Padronizado nome "Alt-UlanziDial", foco inicial explícito e suporte
          completo a WM_DPICHANGED multi-monitor.
          Linhas afetadas: 120-310.
================================================================================
*/

#include "app_constants.h"
#include "win_utils.h"

#include <windows.h>
#include <commctrl.h>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

namespace altulanzi {

namespace {

constexpr wchar_t kUninstallerWndClass[] = L"AltUlanziDial_UninstallerWnd";
constexpr int kClientW = 460;
constexpr int kClientH = 210;

constexpr int kCtrlRemoveConfigChk = 101;
constexpr int kCtrlUninstallBtn = 102;
constexpr int kCtrlCancelBtn = 103;

std::filesystem::path detect_install_dir() {
    if (const auto installed = detect_existing_installation(); installed.has_value()) {
        return installed->install_dir;
    }

    const auto self = get_current_exe_path();
    if (self.has_parent_path()) {
        return self.parent_path();
    }
    return get_default_install_dir();
}

void schedule_self_delete(
    const std::filesystem::path& self_exe, const std::filesystem::path& install_dir) {
    const std::wstring cmd = L"cmd.exe /c ping -n 2 127.0.0.1 >nul & del /f /q \"" +
                             self_exe.wstring() + L"\" & rmdir \"" + install_dir.wstring() + L"\"";

    std::wstring mutable_cmd = cmd;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    if (CreateProcessW(
            nullptr, mutable_cmd.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

bool perform_uninstall(bool remove_config, bool self_delete_after) {
    const auto install_dir = detect_install_dir();
    const auto self_exe = get_current_exe_path();

    // 1. Encerra instância ativa do aplicativo
    stop_running_app_instance(5000);

    // 2. Remove entradas do Registro (Autostart + Aplicativos Instalados)
    set_autostart_enabled(false, {});
    unregister_uninstall_entry();

    // 3. Remove atalhos do Menu Iniciar
    std::error_code ec;
    const auto sm_dir = get_start_menu_dir();
    if (!sm_dir.empty()) {
        std::filesystem::remove_all(sm_dir, ec);
    }

    // 4. Remove executável do aplicativo
    const auto app_exe = install_dir / kAppExeName;
    if (std::filesystem::exists(app_exe, ec)) {
        std::filesystem::remove(app_exe, ec);
    }

    // 5. Opcionalmente remove pasta de configurações (%AppData%\AltUlanziDial)
    if (remove_config) {
        const auto cfg_dir = get_config_dir();
        if (!cfg_dir.empty()) {
            std::filesystem::remove_all(cfg_dir, ec);
        }
    }

    // 6. Remove o próprio uninstall.exe (se estiver dentro da pasta instalada)
    if (self_delete_after && !self_exe.empty()) {
        const auto expected_uninst = install_dir / kUninstallExeName;
        std::error_code eq_ec;
        if (std::filesystem::equivalent(self_exe, expected_uninst, eq_ec)) {
            schedule_self_delete(self_exe, install_dir);
        } else {
            if (std::filesystem::exists(expected_uninst, ec)) {
                std::filesystem::remove(expected_uninst, ec);
            }
            std::filesystem::remove(install_dir, ec);
        }
    }

    return true;
}

class UninstallerWindow {
public:
    explicit UninstallerWindow(HINSTANCE instance) : instance_(instance) {}

    int run() {
        dpi_ = get_dpi_for_window_or_system(nullptr);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &UninstallerWindow::wnd_proc;
        wc.hInstance = instance_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = kUninstallerWndClass;
        wc.hIcon = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
        wc.hIconSm = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
        RegisterClassExW(&wc);

        const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        int w = 0;
        int h = 0;
        compute_window_size_for_dpi(kClientW, kClientH, style, 0, dpi_, w, h);
        const int x = std::max(0, (GetSystemMetrics(SM_CXSCREEN) - w) / 2);
        const int y = std::max(0, (GetSystemMetrics(SM_CYSCREEN) - h) / 2);

        const std::wstring caption = L"Desinstalar " + std::wstring(kAppDisplayName);
        hwnd_ = CreateWindowExW(
            0, kUninstallerWndClass, caption.c_str(),
            style, x, y, w, h, nullptr, nullptr, instance_, this);
        if (!hwnd_) return 1;

        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
        if (btn_cancel_) {
            SetFocus(btn_cancel_);
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (IsDialogMessageW(hwnd_, &msg)) continue;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        return exit_code_;
    }

private:
    struct LayoutItem {
        HWND hwnd = nullptr;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        bool title = false;
    };

    int sx(int px) const { return MulDiv(px, static_cast<int>(dpi_), 96); }

    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        UninstallerWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<UninstallerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd_ = hwnd;
        } else {
            self = reinterpret_cast<UninstallerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        return self ? self->handle_message(msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
    }

    void recreate_fonts() {
        HFONT old_f = font_;
        HFONT old_t = title_font_;

        LOGFONTW lf{};
        lf.lfHeight = -MulDiv(9, static_cast<int>(dpi_), 72);
        lf.lfWeight = FW_NORMAL;
        lf.lfCharSet = DEFAULT_CHARSET;
        wcscpy_s(lf.lfFaceName, L"Segoe UI");
        font_ = CreateFontIndirectW(&lf);

        lf.lfHeight = -MulDiv(12, static_cast<int>(dpi_), 72);
        lf.lfWeight = FW_SEMIBOLD;
        title_font_ = CreateFontIndirectW(&lf);

        if (old_f) DeleteObject(old_f);
        if (old_t) DeleteObject(old_t);
    }

    void relayout_controls() {
        for (const auto& item : layout_items_) {
            if (!item.hwnd) continue;
            SetWindowPos(
                item.hwnd, nullptr, sx(item.x), sx(item.y), sx(item.w), sx(item.h),
                SWP_NOZORDER | SWP_NOACTIVATE);
            SendMessageW(
                item.hwnd, WM_SETFONT,
                reinterpret_cast<WPARAM>(item.title ? title_font_ : font_), TRUE);
        }
    }

    void create_controls() {
        dpi_ = get_dpi_for_window_or_system(hwnd_);
        layout_items_.clear();
        recreate_fonts();

        auto track = [&](HWND h, int x, int y, int w, int h_px, bool is_title = false) {
            if (h) layout_items_.push_back(LayoutItem{h, x, y, w, h_px, is_title});
            return h;
        };

        auto label = [&](const wchar_t* text, int x, int y, int w, int h, bool is_title = false) {
            HWND lbl = CreateWindowExW(
                0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
                sx(x), sx(y), sx(w), sx(h), hwnd_, nullptr, instance_, nullptr);
            SendMessageW(
                lbl, WM_SETFONT, reinterpret_cast<WPARAM>(is_title ? title_font_ : font_), TRUE);
            return track(lbl, x, y, w, h, is_title);
        };

        const std::wstring dir = detect_install_dir().wstring();
        const std::wstring heading = L"Desinstalar " + std::wstring(kAppDisplayName);
        label(heading.c_str(), 18, 14, 420, 26, true);
        label(
            (L"O aplicativo será encerrado e removido de:\n" + dir).c_str(),
            18, 46, 424, 44, false);

        chk_remove_cfg_ = track(
            CreateWindowExW(
                0, L"BUTTON", L"Remover também minhas configurações salvas (config.ini)",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                sx(18), sx(106), sx(420), sx(24), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlRemoveConfigChk)), instance_,
                nullptr),
            18, 106, 420, 24);
        SendMessageW(chk_remove_cfg_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

        HWND btn_uninst = track(
            CreateWindowExW(
                0, L"BUTTON", L"Desinstalar",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                sx(242), sx(160), sx(98), sx(30), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlUninstallBtn)), instance_,
                nullptr),
            242, 160, 98, 30);
        SendMessageW(btn_uninst, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

        btn_cancel_ = track(
            CreateWindowExW(
                0, L"BUTTON", L"Cancelar",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                sx(346), sx(160), sx(96), sx(30), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlCancelBtn)), instance_, nullptr),
            346, 160, 96, 30);
        SendMessageW(btn_cancel_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    }

    LRESULT handle_message(UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
            case WM_CREATE:
                create_controls();
                return 0;

            case WM_DPICHANGED: {
                const UINT new_dpi = HIWORD(wp);
                if (new_dpi > 0) dpi_ = new_dpi;
                recreate_fonts();
                const RECT* suggested = reinterpret_cast<const RECT*>(lp);
                const DWORD style = static_cast<DWORD>(GetWindowLongW(hwnd_, GWL_STYLE));
                const DWORD ex_style = static_cast<DWORD>(GetWindowLongW(hwnd_, GWL_EXSTYLE));
                int win_w = 0;
                int win_h = 0;
                compute_window_size_for_dpi(kClientW, kClientH, style, ex_style, dpi_, win_w, win_h);
                const int x = suggested ? suggested->left : 0;
                const int y = suggested ? suggested->top : 0;
                SetWindowPos(hwnd_, nullptr, x, y, win_w, win_h, SWP_NOZORDER | SWP_NOACTIVATE);
                relayout_controls();
                InvalidateRect(hwnd_, nullptr, TRUE);
                return 0;
            }

            case WM_COMMAND:
                if (LOWORD(wp) == kCtrlUninstallBtn) {
                    const bool rm_cfg =
                        SendMessageW(chk_remove_cfg_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    perform_uninstall(rm_cfg, true);
                    const std::wstring msg_ok =
                        std::wstring(kAppDisplayName) + L" foi desinstalado com sucesso.";
                    const std::wstring cap_ok = L"Desinstalar " + std::wstring(kAppDisplayName);
                    MessageBoxW(hwnd_, msg_ok.c_str(), cap_ok.c_str(), MB_ICONINFORMATION | MB_OK);
                    exit_code_ = 0;
                    DestroyWindow(hwnd_);
                    return 0;
                }
                if (LOWORD(wp) == kCtrlCancelBtn) {
                    exit_code_ = 1;
                    DestroyWindow(hwnd_);
                    return 0;
                }
                break;

            case WM_CLOSE:
                exit_code_ = 1;
                DestroyWindow(hwnd_);
                return 0;

            case WM_DESTROY:
                layout_items_.clear();
                if (font_) DeleteObject(font_);
                if (title_font_) DeleteObject(title_font_);
                PostQuitMessage(exit_code_);
                return 0;

            default:
                break;
        }
        return DefWindowProcW(hwnd_, msg, wp, lp);
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    HFONT title_font_ = nullptr;
    UINT dpi_ = 96;
    int exit_code_ = 0;

    std::vector<LayoutItem> layout_items_;
    HWND chk_remove_cfg_ = nullptr;
    HWND btn_cancel_ = nullptr;
};

}  // namespace

}  // namespace altulanzi

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR cmd_line, int) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    if (cmd_line &&
        (wcsstr(cmd_line, L"/S") || wcsstr(cmd_line, L"/s") || wcsstr(cmd_line, L"--silent"))) {
        const bool rm_cfg = (wcsstr(cmd_line, L"/REMOVECONFIG") != nullptr);
        altulanzi::perform_uninstall(rm_cfg, true);
        return 0;
    }

    altulanzi::UninstallerWindow win(instance);
    return win.run();
}
