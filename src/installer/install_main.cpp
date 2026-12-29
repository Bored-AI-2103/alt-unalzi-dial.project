/*
================================================================================
 NOME DO ARQUIVO : install_main.cpp
 DESCRIÇÃO       : Instalador nativo C++ Win32 (install.exe) auto-contido para
                   o Alt-UlanziDial. Extrai AltUlanziDial.exe e uninstall.exe
                   embutidos via RCDATA, instala por usuário em %LocalAppData%,
                   cria atalhos no Menu Iniciar, registra em Aplicativos
                   Instalados e configura autostart opcional.
 SAÍDA DE DADOS  : Instalação completa em %LocalAppData%\AltUlanziDial (ou
                   pasta escolhida), atalhos .lnk e chaves HKCU.
 SAÍDA DE ERROS  : Código de saída diferente de 0 e MessageBox em caso de erro.
 VERSÃO ATUAL    : 1.3
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial do instalador Win32 com payloads RCDATA e suporte /S.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionada detecção de versão anterior instalada com pergunta de
          confirmação para atualização, preservação da pasta/autostart e
          versão dinâmica via kAppVersion (Wave 3).
          Linhas afetadas: 125-430.
 [v1.2] - Definido foco inicial no botão Atualizar quando em modo de
          atualização (Wave 7).
          Linhas afetadas: 185-190, 295-305, 425-430.
 [v1.3] - Padronizado nome "Alt-UlanziDial", foco inicial explícito também em
          instalação limpa e suporte completo a WM_DPICHANGED multi-monitor.
          Linhas afetadas: 95-490.
================================================================================
*/

#include "app_constants.h"
#include "win_utils.h"

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

namespace altulanzi {

namespace {

constexpr wchar_t kInstallerWndClass[] = L"AltUlanziDial_InstallerWnd";
constexpr int kClientW = 490;
constexpr int kClientH = 285;

constexpr int kCtrlPathEdit = 101;
constexpr int kCtrlBrowseBtn = 102;
constexpr int kCtrlStartMenuChk = 103;
constexpr int kCtrlAutostartChk = 104;
constexpr int kCtrlLaunchChk = 105;
constexpr int kCtrlInstallBtn = 106;
constexpr int kCtrlCancelBtn = 107;

struct InstallOptions {
    std::filesystem::path install_dir;
    bool create_start_menu = true;
    bool enable_autostart = true;
    bool launch_after = true;
    bool silent = false;
};

bool extract_rcdata_to_file(HINSTANCE instance, int res_id, const std::filesystem::path& dest) {
    HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(res_id), RT_RCDATA);
    if (!res) return false;

    const DWORD size = SizeofResource(instance, res);
    HGLOBAL loaded = LoadResource(instance, res);
    if (!loaded || size == 0) return false;

    const void* data = LockResource(loaded);
    if (!data) return false;

    std::ofstream ofs(dest, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs.write(reinterpret_cast<const char*>(data), static_cast<std::streamsize>(size));
    return ofs.good();
}

bool perform_install(HINSTANCE instance, const InstallOptions& opts, std::wstring& error_out) {
    stop_running_app_instance(5000);

    std::error_code ec;
    std::filesystem::create_directories(opts.install_dir, ec);
    if (ec) {
        error_out = L"Não foi possível criar a pasta de instalação:\n" + opts.install_dir.wstring();
        return false;
    }

    const auto app_dst = opts.install_dir / kAppExeName;
    const auto uninst_dst = opts.install_dir / kUninstallExeName;

    if (!extract_rcdata_to_file(instance, kResIdPayloadAppExe, app_dst)) {
        error_out = L"Não foi possível gravar " + app_dst.wstring() +
                    L".\nVerifique se o aplicativo não está bloqueado.";
        return false;
    }

    if (!extract_rcdata_to_file(instance, kResIdPayloadUninstallExe, uninst_dst)) {
        error_out = L"Não foi possível gravar " + uninst_dst.wstring() + L".";
        return false;
    }

    if (opts.create_start_menu) {
        const auto sm_dir = get_start_menu_dir();
        if (!sm_dir.empty()) {
            // Remove atalhos antigos sem hífen caso existam de versões anteriores
            std::filesystem::remove(sm_dir / L"AltUlanziDial.lnk", ec);
            std::filesystem::remove(sm_dir / L"Desinstalar AltUlanziDial.lnk", ec);

            create_windows_shortcut(
                sm_dir / L"Alt-UlanziDial.lnk", app_dst,
                L"Controlador nativo para Ulanzi D100H (Dial)", opts.install_dir);
            create_windows_shortcut(
                sm_dir / L"Desinstalar Alt-UlanziDial.lnk", uninst_dst,
                L"Remover Alt-UlanziDial do sistema", opts.install_dir);
        }
    }

    register_uninstall_entry(opts.install_dir, app_dst, uninst_dst);
    set_autostart_enabled(opts.enable_autostart, app_dst);

    if (opts.launch_after) {
        ShellExecuteW(
            nullptr, L"open", app_dst.c_str(), nullptr, opts.install_dir.c_str(), SW_SHOWNORMAL);
    }
    return true;
}

std::wstring get_edit_text(HWND hwnd) {
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return {};
    std::wstring s(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(hwnd, s.data(), len + 1);
    s.resize(static_cast<size_t>(len));
    return s;
}

bool ask_update_confirmation(
    HWND owner, const std::filesystem::path& existing_dir, const std::wstring& existing_version) {
    std::wstring msg = L"Foi encontrada uma instalação anterior do ";
    msg += kAppDisplayName;
    if (!existing_version.empty()) {
        msg += L" (v" + existing_version + L")";
    }
    msg += L" em:\n" + existing_dir.wstring() + L"\n\n";
    msg += L"Deseja atualizar para a versão ";
    msg += kAppVersion;
    msg += L"?\n(Suas configurações salvas serão preservadas.)";

    const std::wstring caption = std::wstring(kAppDisplayName) + L" — Atualizar Instalação";
    return MessageBoxW(
               owner, msg.c_str(), caption.c_str(),
               MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON1) == IDYES;
}

class InstallerWindow {
public:
    InstallerWindow(HINSTANCE instance, std::optional<InstalledAppInfo> existing)
        : instance_(instance),
          existing_(std::move(existing)),
          is_update_(existing_.has_value()) {}

    int run() {
        dpi_ = get_dpi_for_window_or_system(nullptr);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &InstallerWindow::wnd_proc;
        wc.hInstance = instance_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = kInstallerWndClass;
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

        const std::wstring caption =
            (is_update_ ? L"Atualizar " : L"Instalar ") + std::wstring(kAppDisplayName);
        hwnd_ = CreateWindowExW(
            0, kInstallerWndClass, caption.c_str(),
            style, x, y, w, h, nullptr, nullptr, instance_, this);
        if (!hwnd_) return 1;

        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
        if (is_update_ && btn_install_) {
            SetFocus(btn_install_);
        } else if (path_edit_) {
            SetFocus(path_edit_);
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
        InstallerWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<InstallerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd_ = hwnd;
        } else {
            self = reinterpret_cast<InstallerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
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

        const std::wstring heading =
            (is_update_ ? L"Atualização do " : L"Instalação do ") +
            std::wstring(kAppDisplayName) + L" v" + std::wstring(kAppVersion);
        label(heading.c_str(), 18, 14, 450, 26, true);

        const wchar_t* subtitle =
            is_update_
                ? L"Atualiza a instalação existente do controlador do Ulanzi D100H mantendo "
                  L"suas configurações salvas."
                : L"Instala o controlador nativo do Ulanzi D100H para o usuário atual (sem exigir "
                  L"permissão de administrador).";
        label(subtitle, 18, 44, 454, 34, false);

        const std::filesystem::path initial_dir =
            existing_.has_value() ? existing_->install_dir : get_default_install_dir();

        label(L"Pasta de destino:", 18, 86, 200, 18, false);
        path_edit_ = track(
            CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT", initial_dir.c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                sx(18), sx(106), sx(368), sx(24), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlPathEdit)), instance_, nullptr),
            18, 106, 368, 24);
        SendMessageW(path_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

        HWND btn_browse = track(
            CreateWindowExW(
                0, L"BUTTON", L"Procurar...",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                sx(392), sx(105), sx(80), sx(26), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlBrowseBtn)), instance_, nullptr),
            392, 105, 80, 26);
        SendMessageW(btn_browse, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

        auto checkbox = [&](const wchar_t* text, int y, int id, bool checked) {
            HWND cb = track(
                CreateWindowExW(
                    0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                    sx(18), sx(y), sx(440), sx(22), hwnd_,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr),
                18, y, 440, 22);
            SendMessageW(cb, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
            SendMessageW(cb, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
            return cb;
        };

        const bool default_autostart = is_update_ ? is_autostart_enabled() : true;
        chk_start_menu_ = checkbox(L"Criar atalho no Menu Iniciar", 144, kCtrlStartMenuChk, true);
        chk_autostart_ = checkbox(
            L"Iniciar automaticamente com o Windows", 170, kCtrlAutostartChk, default_autostart);
        const std::wstring launch_lbl =
            L"Iniciar o " + std::wstring(kAppDisplayName) +
            (is_update_ ? L" ao concluir a atualização" : L" ao concluir a instalação");
        chk_launch_ = checkbox(launch_lbl.c_str(), 196, kCtrlLaunchChk, true);

        btn_install_ = track(
            CreateWindowExW(
                0, L"BUTTON", is_update_ ? L"Atualizar" : L"Instalar",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                sx(274), sx(238), sx(96), sx(30), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlInstallBtn)), instance_,
                nullptr),
            274, 238, 96, 30);
        SendMessageW(btn_install_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

        HWND btn_cancel = track(
            CreateWindowExW(
                0, L"BUTTON", L"Cancelar",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                sx(376), sx(238), sx(96), sx(30), hwnd_,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlCancelBtn)), instance_, nullptr),
            376, 238, 96, 30);
        SendMessageW(btn_cancel, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    }

    void browse_folder() {
        BROWSEINFOW bi{};
        bi.hwndOwner = hwnd_;
        const std::wstring prompt =
            L"Selecione a pasta de instalação do " + std::wstring(kAppDisplayName) + L":";
        bi.lpszTitle = prompt.c_str();
        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
        PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
        if (pidl) {
            wchar_t path[MAX_PATH] = {};
            if (SHGetPathFromIDListW(pidl, path)) {
                std::filesystem::path chosen(path);
                if (chosen.filename() != kAppName) {
                    chosen /= kAppName;
                }
                SetWindowTextW(path_edit_, chosen.c_str());
            }
            CoTaskMemFree(pidl);
        }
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
                switch (LOWORD(wp)) {
                    case kCtrlBrowseBtn:
                        browse_folder();
                        return 0;

                    case kCtrlInstallBtn: {
                        InstallOptions opts;
                        opts.install_dir = get_edit_text(path_edit_);
                        if (opts.install_dir.empty()) {
                            opts.install_dir = get_default_install_dir();
                        }

                        bool same_as_confirmed = false;
                        if (existing_.has_value()) {
                            std::error_code eq_ec;
                            same_as_confirmed = std::filesystem::equivalent(
                                opts.install_dir, existing_->install_dir, eq_ec);
                        }
                        if (!same_as_confirmed && has_existing_installation_at(opts.install_dir)) {
                            if (!ask_update_confirmation(hwnd_, opts.install_dir, L"")) {
                                return 0;
                            }
                            is_update_ = true;
                        }

                        opts.create_start_menu =
                            SendMessageW(chk_start_menu_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        opts.enable_autostart =
                            SendMessageW(chk_autostart_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                        opts.launch_after =
                            SendMessageW(chk_launch_, BM_GETCHECK, 0, 0) == BST_CHECKED;

                        std::wstring err;
                        if (perform_install(instance_, opts, err)) {
                            const std::wstring ok_msg =
                                std::wstring(kAppDisplayName) +
                                (is_update_ ? L" atualizado com sucesso em:\n"
                                            : L" instalado com sucesso em:\n") +
                                opts.install_dir.wstring();
                            const std::wstring ok_cap =
                                (is_update_ ? L"Atualizar " : L"Instalar ") +
                                std::wstring(kAppDisplayName);
                            MessageBoxW(
                                hwnd_, ok_msg.c_str(), ok_cap.c_str(), MB_ICONINFORMATION | MB_OK);
                            exit_code_ = 0;
                            DestroyWindow(hwnd_);
                        } else {
                            MessageBoxW(
                                hwnd_, err.c_str(), L"Erro na Instalação", MB_ICONERROR | MB_OK);
                        }
                        return 0;
                    }

                    case kCtrlCancelBtn:
                        exit_code_ = 1;
                        DestroyWindow(hwnd_);
                        return 0;

                    default:
                        break;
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
    std::optional<InstalledAppInfo> existing_;
    bool is_update_ = false;
    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    HFONT title_font_ = nullptr;
    UINT dpi_ = 96;
    int exit_code_ = 0;

    std::vector<LayoutItem> layout_items_;
    HWND path_edit_ = nullptr;
    HWND chk_start_menu_ = nullptr;
    HWND chk_autostart_ = nullptr;
    HWND chk_launch_ = nullptr;
    HWND btn_install_ = nullptr;
};

}  // namespace

}  // namespace altulanzi

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR cmd_line, int) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    if (cmd_line &&
        (wcsstr(cmd_line, L"/S") || wcsstr(cmd_line, L"/s") || wcsstr(cmd_line, L"--silent"))) {
        altulanzi::InstallOptions opts;
        if (const auto existing = altulanzi::detect_existing_installation(); existing.has_value()) {
            opts.install_dir = existing->install_dir;
        } else {
            opts.install_dir = altulanzi::get_default_install_dir();
        }
        opts.silent = true;
        opts.launch_after = false;

        if (const wchar_t* d = wcsstr(cmd_line, L"/D=")) {
            std::wstring raw(d + 3);
            if (!raw.empty() && raw.front() == L'"' && raw.back() == L'"' && raw.size() >= 2) {
                raw = raw.substr(1, raw.size() - 2);
            }
            if (!raw.empty()) {
                opts.install_dir = raw;
            }
        }
        if (wcsstr(cmd_line, L"/NOSTARTMENU")) opts.create_start_menu = false;
        if (wcsstr(cmd_line, L"/NOAUTOSTART")) opts.enable_autostart = false;

        std::wstring err;
        const bool ok = altulanzi::perform_install(instance, opts, err);
        if (SUCCEEDED(co_hr)) CoUninitialize();
        return ok ? 0 : 1;
    }

    auto existing = altulanzi::detect_existing_installation();
    if (existing.has_value()) {
        if (!altulanzi::ask_update_confirmation(nullptr, existing->install_dir, existing->version)) {
            if (SUCCEEDED(co_hr)) CoUninitialize();
            return 0;
        }
    }

    altulanzi::InstallerWindow win(instance, std::move(existing));
    const int rc = win.run();
    if (SUCCEEDED(co_hr)) CoUninitialize();
    return rc;
}
