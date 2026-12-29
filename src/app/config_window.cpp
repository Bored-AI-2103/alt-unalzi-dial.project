/*
================================================================================
 NOME DO ARQUIVO : config_window.cpp
 DESCRIÇÃO       : Implementação da janela Win32 de configuração do AltUlanziDial
                   com tabela de 10 botões, captura de atalhos/mídia, tempo de
                   toque longo, MAC opcional, autostart e status BLE ao vivo.
 SAÍDA DE DADOS  : Dispara SaveCallback e ReconnectCallback para o host principal.
 SAÍDA DE ERROS  : Clamp de long_press_ms dentro dos limites seguros (200..3000 ms).
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial da janela de configuração nativa Win32.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Coluna ID no formato "Descrição (ID)", coluna renomeada para
          "Custom Name" e suporte completo a WM_DPICHANGED entre monitores
          (Wave 7).
          Linhas afetadas: 33-38, 102-260, 345-415.
 [v1.2] - Padronizado título "Alt-UlanziDial" e adotado AdjustWindowRectExForDpi
          + GetDpiForWindow via win_utils para precisão multi-monitor.
          Linhas afetadas: 22-26, 62-72, 100-140, 455-485.
================================================================================
*/

#include "config_window.h"

#include "app_constants.h"
#include "win_utils.h"

#include <algorithm>
#include <cstdio>
#include <cwchar>

namespace altulanzi {

namespace {

constexpr wchar_t kConfigWindowClass[] = L"AltUlanziDial_ConfigWindow";

constexpr int kClientWidthPx = 900;
constexpr int kClientHeightPx = 520;
constexpr int kColIdX = 14;
constexpr int kColIdW = 212;
constexpr int kColNameX = 232;
constexpr int kColNameW = 190;
constexpr int kColShortX = 432;
constexpr int kColShortW = 222;
constexpr int kColLongX = 664;
constexpr int kColLongW = 222;
constexpr int kRowStartY = 58;
constexpr int kRowStepY = 30;
constexpr int kCtrlHeight = 24;

constexpr int kCtrlBtnReconnect = 2001;
constexpr int kCtrlBtnDefaults = 2002;
constexpr int kCtrlBtnSave = 2003;
constexpr int kCtrlBtnClose = 2004;
constexpr int kCtrlShortMenuBase = 3000;
constexpr int kCtrlLongMenuBase = 3100;

std::wstring get_window_text(HWND hwnd) {
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return {};
    std::wstring text(static_cast<size_t>(len + 1), L'\0');
    GetWindowTextW(hwnd, text.data(), len + 1);
    text.resize(static_cast<size_t>(len));
    return text;
}

}  // namespace

ConfigWindow::~ConfigWindow() {
    close();
}

int ConfigWindow::sx(int px) const {
    return MulDiv(px, static_cast<int>(dpi_), 96);
}

void ConfigWindow::show(
    HINSTANCE instance,
    const AppConfig& current_config,
    bool autostart_enabled,
    const BleStatusInfo& ble_status,
    SaveCallback on_save,
    ReconnectCallback on_reconnect) {
    on_save_ = std::move(on_save);
    on_reconnect_ = std::move(on_reconnect);
    ble_status_ = ble_status;

    if (hwnd_) {
        load_into_controls(current_config, autostart_enabled);
        update_ble_status(ble_status);
        ShowWindow(hwnd_, SW_RESTORE);
        SetForegroundWindow(hwnd_);
        return;
    }

    instance_ = instance;
    initial_config_ = current_config;
    initial_autostart_ = autostart_enabled;
    dpi_ = get_dpi_for_window_or_system(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &ConfigWindow::wnd_proc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kConfigWindowClass;
    wc.hIcon = static_cast<HICON>(LoadImageW(
        instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    int win_w = 0;
    int win_h = 0;
    compute_window_size_for_dpi(kClientWidthPx, kClientHeightPx, style, 0, dpi_, win_w, win_h);

    const int screen_w = GetSystemMetrics(SM_CXSCREEN);
    const int screen_h = GetSystemMetrics(SM_CYSCREEN);
    const int pos_x = std::max(0, (screen_w - win_w) / 2);
    const int pos_y = std::max(0, (screen_h - win_h) / 2);

    const std::wstring title =
        std::wstring(kAppDisplayName) + L" — Configurar Botões e Dial";
    hwnd_ = CreateWindowExW(
        0, kConfigWindowClass, title.c_str(),
        style, pos_x, pos_y, win_w, win_h, nullptr, nullptr, instance_, this);

    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
        SetForegroundWindow(hwnd_);
    }
}

void ConfigWindow::close() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void ConfigWindow::update_ble_status(const BleStatusInfo& status) {
    ble_status_ = status;
    if (ble_status_label_) {
        const std::wstring text = L"Status BLE: " + status.message;
        SetWindowTextW(ble_status_label_, text.c_str());
    }
}

void ConfigWindow::recreate_fonts() {
    HFONT old_font = font_;
    HFONT old_bold = bold_font_;

    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(9, static_cast<int>(dpi_), 72);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, L"Segoe UI");
    font_ = CreateFontIndirectW(&lf);

    lf.lfWeight = FW_SEMIBOLD;
    bold_font_ = CreateFontIndirectW(&lf);

    if (old_font) DeleteObject(old_font);
    if (old_bold) DeleteObject(old_bold);
}

void ConfigWindow::relayout_controls() {
    for (const auto& item : layout_items_) {
        if (!item.hwnd) continue;
        SetWindowPos(
            item.hwnd, nullptr, sx(item.x), sx(item.y), sx(item.w), sx(item.h),
            SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(
            item.hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(item.bold ? bold_font_ : font_), TRUE);
    }

    for (size_t i = 0; i < kDialButtonCount; ++i) {
        const int y = kRowStartY + static_cast<int>(i) * kRowStepY;
        if (short_pickers_[i]) {
            short_pickers_[i]->reposition(
                sx(kColShortX), sx(y), sx(kColShortW), sx(kCtrlHeight), font_);
        }
        if (long_pickers_[i]) {
            long_pickers_[i]->reposition(
                sx(kColLongX), sx(y), sx(kColLongW), sx(kCtrlHeight), font_);
        }
    }
}

void ConfigWindow::create_controls() {
    dpi_ = get_dpi_for_window_or_system(hwnd_);
    layout_items_.clear();
    recreate_fonts();

    auto track = [&](HWND h, int x, int y, int w, int h_px, bool bold) {
        if (h) {
            layout_items_.push_back(LayoutItem{h, x, y, w, h_px, bold});
        }
        return h;
    };

    auto make_label = [&](const wchar_t* text, int x, int y, int w, int h, bool bold = false) {
        HWND lbl = CreateWindowExW(
            0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
            sx(x), sx(y), sx(w), sx(h), hwnd_, nullptr, instance_, nullptr);
        SendMessageW(lbl, WM_SETFONT, reinterpret_cast<WPARAM>(bold ? bold_font_ : font_), TRUE);
        return track(lbl, x, y, w, h, bold);
    };

    make_label(
        L"Clique em qualquer campo de ação e pressione o atalho desejado (Backspace limpa), ou "
        L"clique em \u25BE para escolher funções de mídia/sistema.",
        14, 10, kClientWidthPx - 28, 20, false);

    // Cabeçalho da grade de 10 comandos
    make_label(L"ID", kColIdX, 36, kColIdW, 18, true);
    make_label(L"Custom Name", kColNameX, 36, kColNameW, 18, true);
    make_label(L"Ação Curta / Giro", kColShortX, 36, kColShortW, 18, true);
    make_label(L"Ação Longa", kColLongX, 36, kColLongW, 18, true);

    const AppConfig defaults = make_default_config();

    for (size_t i = 0; i < kDialButtonCount; ++i) {
        const int y = kRowStartY + static_cast<int>(i) * kRowStepY;
        const auto& btn = initial_config_.buttons[i];

        wchar_t id_buf[96] = {};
        swprintf(
            id_buf, 96, L"%ls (0x%02X)", defaults.buttons[i].label.c_str(),
            static_cast<unsigned>(btn.func_id));
        make_label(id_buf, kColIdX, y + 4, kColIdW, 18, false);

        HWND edit = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            sx(kColNameX), sx(y), sx(kColNameW), sx(kCtrlHeight), hwnd_, nullptr, instance_,
            nullptr);
        SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
        label_edits_[i] = track(edit, kColNameX, y, kColNameW, kCtrlHeight, false);

        short_pickers_[i] = std::make_unique<ActionPickerControl>();
        short_pickers_[i]->create(
            hwnd_, instance_, font_, sx(kColShortX), sx(y), sx(kColShortW), sx(kCtrlHeight),
            kCtrlShortMenuBase + static_cast<int>(i), true);

        long_pickers_[i] = std::make_unique<ActionPickerControl>();
        long_pickers_[i]->create(
            hwnd_, instance_, font_, sx(kColLongX), sx(y), sx(kColLongW), sx(kCtrlHeight),
            kCtrlLongMenuBase + static_cast<int>(i), btn.supports_long_press);
    }

    // Painel de opções globais e status BLE
    const int grp_y = kRowStartY + static_cast<int>(kDialButtonCount) * kRowStepY + 8;
    const int grp_w = kClientWidthPx - 28;
    HWND grp = CreateWindowExW(
        0, L"BUTTON", L"Opções Gerais e Conexão Bluetooth",
        WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
        sx(14), sx(grp_y), sx(grp_w), sx(98), hwnd_, nullptr, instance_, nullptr);
    SendMessageW(grp, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);
    track(grp, 14, grp_y, grp_w, 98, true);

    make_label(L"Tempo de toque longo (ms):", 28, grp_y + 26, 175, 20, false);
    long_press_edit_ = track(
        CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"600",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_NUMBER | ES_RIGHT,
            sx(206), sx(grp_y + 22), sx(68), sx(24), hwnd_, nullptr, instance_, nullptr),
        206, grp_y + 22, 68, 24, false);
    SendMessageW(long_press_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    make_label(L"MAC manual (opcional):", 300, grp_y + 26, 152, 20, false);
    mac_edit_ = track(
        CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            sx(454), sx(grp_y + 22), sx(160), sx(24), hwnd_, nullptr, instance_, nullptr),
        454, grp_y + 22, 160, 24, false);
    SendMessageW(mac_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    autostart_check_ = track(
        CreateWindowExW(
            0, L"BUTTON", L"Iniciar com o Windows",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
            sx(636), sx(grp_y + 24), sx(230), sx(22), hwnd_, nullptr, instance_, nullptr),
        636, grp_y + 24, 230, 22, false);
    SendMessageW(autostart_check_, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    ble_status_label_ = make_label(L"Status BLE: ...", 28, grp_y + 62, 720, 22, false);

    HWND btn_reconn = track(
        CreateWindowExW(
            0, L"BUTTON", L"Reconectar",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            sx(764), sx(grp_y + 56), sx(106), sx(26), hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlBtnReconnect)), instance_, nullptr),
        764, grp_y + 56, 106, 26, false);
    SendMessageW(btn_reconn, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    // Rodapé com botões de ação
    const int foot_y = grp_y + 110;
    HWND btn_defaults = track(
        CreateWindowExW(
            0, L"BUTTON", L"Restaurar Padrões",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            sx(14), sx(foot_y), sx(140), sx(30), hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlBtnDefaults)), instance_, nullptr),
        14, foot_y, 140, 30, false);
    SendMessageW(btn_defaults, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    HWND btn_save = track(
        CreateWindowExW(
            0, L"BUTTON", L"Salvar",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            sx(674), sx(foot_y), sx(100), sx(30), hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlBtnSave)), instance_, nullptr),
        674, foot_y, 100, 30, true);
    SendMessageW(btn_save, WM_SETFONT, reinterpret_cast<WPARAM>(bold_font_), TRUE);

    HWND btn_close = track(
        CreateWindowExW(
            0, L"BUTTON", L"Fechar",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            sx(784), sx(foot_y), sx(100), sx(30), hwnd_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlBtnClose)), instance_, nullptr),
        784, foot_y, 100, 30, false);
    SendMessageW(btn_close, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);

    load_into_controls(initial_config_, initial_autostart_);
    update_ble_status(ble_status_);
}

void ConfigWindow::load_into_controls(const AppConfig& cfg, bool autostart) {
    for (size_t i = 0; i < kDialButtonCount; ++i) {
        SetWindowTextW(label_edits_[i], cfg.buttons[i].label.c_str());
        if (short_pickers_[i]) short_pickers_[i]->set_action(cfg.buttons[i].short_action);
        if (long_pickers_[i]) long_pickers_[i]->set_action(cfg.buttons[i].long_action);
    }

    const std::wstring lp = std::to_wstring(cfg.long_press_ms);
    SetWindowTextW(long_press_edit_, lp.c_str());
    SetWindowTextW(mac_edit_, cfg.manual_mac_address.c_str());
    SendMessageW(autostart_check_, BM_SETCHECK, autostart ? BST_CHECKED : BST_UNCHECKED, 0);
}

AppConfig ConfigWindow::read_from_controls() const {
    AppConfig cfg = make_default_config();

    const std::wstring lp_text = get_window_text(long_press_edit_);
    unsigned long lp_val = kDefaultLongPressMs;
    if (!lp_text.empty()) {
        lp_val = wcstoul(lp_text.c_str(), nullptr, 10);
    }
    cfg.long_press_ms = std::clamp(
        static_cast<uint32_t>(lp_val), kMinLongPressMs, kMaxLongPressMs);
    cfg.manual_mac_address = get_window_text(mac_edit_);

    for (size_t i = 0; i < kDialButtonCount; ++i) {
        std::wstring lbl = get_window_text(label_edits_[i]);
        if (!lbl.empty()) {
            cfg.buttons[i].label = std::move(lbl);
        }
        if (short_pickers_[i]) {
            cfg.buttons[i].short_action = short_pickers_[i]->action();
        }
        if (long_pickers_[i] && cfg.buttons[i].supports_long_press) {
            cfg.buttons[i].long_action = long_pickers_[i]->action();
        }
    }
    return cfg;
}

LRESULT CALLBACK ConfigWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    ConfigWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<ConfigWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<ConfigWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handle_message(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT ConfigWindow::handle_message(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            create_controls();
            return 0;

        case WM_COMMAND: {
            const int id = LOWORD(wp);
            if (id >= kCtrlShortMenuBase &&
                id < kCtrlShortMenuBase + static_cast<int>(kDialButtonCount)) {
                const size_t idx = static_cast<size_t>(id - kCtrlShortMenuBase);
                if (short_pickers_[idx]) short_pickers_[idx]->open_preset_menu();
                return 0;
            }
            if (id >= kCtrlLongMenuBase &&
                id < kCtrlLongMenuBase + static_cast<int>(kDialButtonCount)) {
                const size_t idx = static_cast<size_t>(id - kCtrlLongMenuBase);
                if (long_pickers_[idx]) long_pickers_[idx]->open_preset_menu();
                return 0;
            }

            switch (id) {
                case kCtrlBtnReconnect:
                    if (on_reconnect_) on_reconnect_();
                    return 0;

                case kCtrlBtnDefaults: {
                    const bool autostart =
                        SendMessageW(autostart_check_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    load_into_controls(make_default_config(), autostart);
                    return 0;
                }

                case kCtrlBtnSave: {
                    const AppConfig updated = read_from_controls();
                    const bool autostart =
                        SendMessageW(autostart_check_, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    if (!updated.manual_mac_address.empty() &&
                        !parse_mac_address(updated.manual_mac_address).has_value()) {
                        MessageBoxW(
                            hwnd_,
                            L"Endereço MAC inválido. Use o formato AA:BB:CC:DD:EE:FF ou deixe "
                            L"em branco para detecção automática.",
                            kAppDisplayName, MB_ICONWARNING | MB_OK);
                        return 0;
                    }
                    if (on_save_) on_save_(updated, autostart);
                    close();
                    return 0;
                }

                case kCtrlBtnClose:
                    close();
                    return 0;

                default:
                    break;
            }
            break;
        }

        case WM_DPICHANGED: {
            const UINT new_dpi = HIWORD(wp);
            if (new_dpi > 0) {
                dpi_ = new_dpi;
            }
            recreate_fonts();
            const RECT* suggested = reinterpret_cast<const RECT*>(lp);
            const DWORD style = static_cast<DWORD>(GetWindowLongW(hwnd_, GWL_STYLE));
            const DWORD ex_style = static_cast<DWORD>(GetWindowLongW(hwnd_, GWL_EXSTYLE));
            int win_w = 0;
            int win_h = 0;
            compute_window_size_for_dpi(
                kClientWidthPx, kClientHeightPx, style, ex_style, dpi_, win_w, win_h);
            const int x = suggested ? suggested->left : 0;
            const int y = suggested ? suggested->top : 0;
            SetWindowPos(hwnd_, nullptr, x, y, win_w, win_h, SWP_NOZORDER | SWP_NOACTIVATE);
            relayout_controls();
            InvalidateRect(hwnd_, nullptr, TRUE);
            return 0;
        }

        case WM_CLOSE:
            close();
            return 0;

        case WM_NCDESTROY:
            layout_items_.clear();
            for (auto& p : short_pickers_) p.reset();
            for (auto& p : long_pickers_) p.reset();
            if (font_) {
                DeleteObject(font_);
                font_ = nullptr;
            }
            if (bold_font_) {
                DeleteObject(bold_font_);
                bold_font_ = nullptr;
            }
            hwnd_ = nullptr;
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace altulanzi
