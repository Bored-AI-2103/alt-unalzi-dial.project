/*
================================================================================
 NOME DO ARQUIVO : about_window.cpp
 DESCRIÇÃO       : Implementação da janela Win32 "About" seguindo o padrão de
                   visual-identity/about.jpeg (card superior azul-claro com
                   ícone 64px, título, autor, versão e data/hora de compilação,
                   histórico em fonte monoespaçada e botão OK estilizado).
 SAÍDA DE DADOS  : Exibição de versão, build timestamp e changelog em pt-BR.
 SAÍDA DE ERROS  : Fallback seguro caso recursos GDI falhem.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial da AboutWindow com suporte a DPI multi-monitor.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Definidos nome "Alt-UlanziDial" e autor "by Bored-AI-2103" na tela
          About (Wave 9).
          Linhas afetadas: 73-84, 178, 289-299.
 [v1.2] - Padronizado título "About — Alt-UlanziDial", uso de constantes
          globais, AdjustWindowRectExForDpi, DM_GETDEFID para tecla Enter,
          ALT_BUILD_TIMESTAMP_WIDE dinâmico e histórico completo de waves.
          Linhas afetadas: 22-145, 165-195, 290-310, 410-445.
================================================================================
*/

#include "about_window.h"

#include "app_constants.h"
#include "win_utils.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace altulanzi {
const wchar_t* get_compiled_build_timestamp();

namespace {

constexpr wchar_t kAboutWindowClass[] = L"AltUlanziDial_AboutWindow";
constexpr int kCtrlOkBtn = 4001;

constexpr int kClientW = 640;
constexpr int kClientH = 480;
constexpr int kMargin = 16;
constexpr int kCardX = kMargin;
constexpr int kCardY = 14;
constexpr int kCardW = kClientW - kMargin * 2;
constexpr int kCardH = 92;
constexpr int kIconSize = 64;
constexpr int kSectionY = kCardY + kCardH + 14;
constexpr int kHistoryY = kSectionY + 24;
constexpr int kHistoryH = 266;
constexpr int kOkW = 120;
constexpr int kOkH = 34;
constexpr int kOkX = kClientW - kMargin - kOkW;
constexpr int kOkY = kHistoryY + kHistoryH + 14;

std::wstring format_build_timestamp() {
    const wchar_t* ts = get_compiled_build_timestamp();
    if (ts && ts[0] != L'\0') {
        return ts;
    }
    return L"";
}

const wchar_t* get_update_history_text() {
    return
        L"==================================================\r\n"
        L"v1.0.11 (29-12-2026) — Consolidação & BLE Estável\r\n"
        L"==================================================\r\n"
        L"  • BLE: acesso direto ao serviço 0x1971 priorizando\r\n"
        L"    cache (sem tocar no HID 0x1812), IGattSession com\r\n"
        L"    MaintainConnection, retentativas pós-boot, backoff\r\n"
        L"    progressivo e fallback com scan BLE ativo.\r\n"
        L"  • Padronizados \"Alt-UlanziDial\" e \"Bored-AI-2103\"\r\n"
        L"    em todas as janelas, recursos e instalador.\r\n"
        L"  • Ajustado DPI multi-monitor (AdjustWindowRectExForDpi)\r\n"
        L"    em todas as janelas e posicionamento da traybar por\r\n"
        L"    monitor, além de saída automática em dist\\install.exe.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.10 (26-12-2026) — Wave 9\r\n"
        L"==================================================\r\n"
        L"  • Definidos nome (\"Alt-UlanziDial\") e autor\r\n"
        L"    (\"by Bored-AI-2103\") na janela About.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.9 (26-12-2026) — Wave 8\r\n"
        L"==================================================\r\n"
        L"  • Adicionada opção \"About\" no menu da traybar e\r\n"
        L"    janela About seguindo visual-identity/about.jpeg.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.8 (26-12-2026) — Wave 7\r\n"
        L"==================================================\r\n"
        L"  • Foco inicial automático no botão \"Atualizar\" ao\r\n"
        L"    abrir o instalador em modo de atualização.\r\n"
        L"  • Menu da traybar ancorado fora da barra de tarefas.\r\n"
        L"  • Janela de configurações: coluna ID no formato\r\n"
        L"    \"Descrição (ID)\" e coluna \"Custom Name\".\r\n"
        L"  • Suporte a DPI multi-monitor (WM_DPICHANGED).\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.7 (26-12-2026) — Wave 6\r\n"
        L"==================================================\r\n"
        L"  • Clique com o botão esquerdo na traybar sem ação;\r\n"
        L"    menu abre somente com o botão direito.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.6 (26-12-2026) — Wave 5\r\n"
        L"==================================================\r\n"
        L"  • Habilitada abertura do menu também com botão direito.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.5 (26-12-2026) — Wave 4\r\n"
        L"==================================================\r\n"
        L"  • Refinado tratamento de eventos de seleção na traybar.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.4 (26-12-2026) — Wave 3\r\n"
        L"==================================================\r\n"
        L"  • Detecção de versão anterior no instalador com\r\n"
        L"    confirmação de atualização preservando config.ini.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.3 (26-12-2026) — Wave 2\r\n"
        L"==================================================\r\n"
        L"  • Ajustes de interação do menu popup na traybar.\r\n"
        L"\r\n"
        L"==================================================\r\n"
        L"v1.0.0 - v1.0.2 (26-12-2026) — Wave 1\r\n"
        L"==================================================\r\n"
        L"  • Aplicativo nativo C++20 Win32 para Ulanzi D100H (Dial).\r\n"
        L"  • Protocolo BLE GATT + TEA + heartbeat 1 s + reconexão.\r\n"
        L"  • Mapeamento de 10 comandos (toque curto/longo e giro).\r\n"
        L"  • Instalador (install.exe) e desinstalador (uninstall.exe)\r\n"
        L"    nativos por usuário com identidade visual oficial.\r\n";
}

}  // namespace

AboutWindow::~AboutWindow() {
    close();
}

int AboutWindow::sx(int px) const {
    return MulDiv(px, static_cast<int>(dpi_), 96);
}

void AboutWindow::show(HINSTANCE instance) {
    if (hwnd_) {
        ShowWindow(hwnd_, SW_RESTORE);
        SetForegroundWindow(hwnd_);
        return;
    }

    instance_ = instance;
    dpi_ = get_dpi_for_window_or_system(nullptr);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &AboutWindow::wnd_proc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = kAboutWindowClass;
    wc.hIcon = static_cast<HICON>(LoadImageW(
        instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR));
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    int win_w = 0;
    int win_h = 0;
    compute_window_size_for_dpi(kClientW, kClientH, style, 0, dpi_, win_w, win_h);
    const int pos_x = std::max(0, (GetSystemMetrics(SM_CXSCREEN) - win_w) / 2);
    const int pos_y = std::max(0, (GetSystemMetrics(SM_CYSCREEN) - win_h) / 2);

    const std::wstring title = L"About — " + std::wstring(kAppDisplayName);
    hwnd_ = CreateWindowExW(
        0, kAboutWindowClass, title.c_str(),
        style, pos_x, pos_y, win_w, win_h, nullptr, nullptr, instance_, this);

    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOW);
        UpdateWindow(hwnd_);
        SetForegroundWindow(hwnd_);
    }
}

void AboutWindow::close() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void AboutWindow::recreate_resources() {
    auto del_font = [](HFONT& f) {
        if (f) {
            DeleteObject(f);
            f = nullptr;
        }
    };
    del_font(title_font_);
    del_font(subtitle_font_);
    del_font(version_font_);
    del_font(section_font_);
    del_font(mono_font_);
    del_font(btn_font_);

    auto make_font = [&](int pt, int weight, const wchar_t* face) {
        LOGFONTW lf{};
        lf.lfHeight = -MulDiv(pt, static_cast<int>(dpi_), 72);
        lf.lfWeight = weight;
        lf.lfCharSet = DEFAULT_CHARSET;
        lf.lfQuality = CLEARTYPE_QUALITY;
        wcscpy_s(lf.lfFaceName, face);
        return CreateFontIndirectW(&lf);
    };

    title_font_ = make_font(18, FW_BOLD, L"Segoe UI");
    subtitle_font_ = make_font(10, FW_NORMAL, L"Segoe UI");
    version_font_ = make_font(10, FW_SEMIBOLD, L"Segoe UI");
    section_font_ = make_font(10, FW_BOLD, L"Segoe UI");
    mono_font_ = make_font(9, FW_NORMAL, L"Consolas");
    btn_font_ = make_font(10, FW_SEMIBOLD, L"Segoe UI");

    if (app_icon_) {
        DestroyIcon(app_icon_);
        app_icon_ = nullptr;
    }
    const int icon_px = sx(kIconSize);
    app_icon_ = static_cast<HICON>(LoadImageW(
        instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, icon_px, icon_px, LR_DEFAULTCOLOR));
}

void AboutWindow::relayout_controls() {
    if (history_edit_) {
        SetWindowPos(
            history_edit_, nullptr, sx(kMargin), sx(kHistoryY), sx(kClientW - kMargin * 2),
            sx(kHistoryH), SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(history_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(mono_font_), TRUE);
    }
    if (ok_btn_) {
        SetWindowPos(
            ok_btn_, nullptr, sx(kOkX), sx(kOkY), sx(kOkW), sx(kOkH),
            SWP_NOZORDER | SWP_NOACTIVATE);
        SendMessageW(ok_btn_, WM_SETFONT, reinterpret_cast<WPARAM>(btn_font_), TRUE);
    }
}

void AboutWindow::create_controls() {
    dpi_ = get_dpi_for_window_or_system(hwnd_);
    card_brush_ = CreateSolidBrush(RGB(238, 246, 253));
    edit_brush_ = CreateSolidBrush(RGB(251, 251, 251));
    recreate_resources();

    history_edit_ = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", get_update_history_text(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY |
            ES_AUTOVSCROLL,
        sx(kMargin), sx(kHistoryY), sx(kClientW - kMargin * 2), sx(kHistoryH),
        hwnd_, nullptr, instance_, nullptr);
    SendMessageW(history_edit_, WM_SETFONT, reinterpret_cast<WPARAM>(mono_font_), TRUE);

    ok_btn_ = CreateWindowExW(
        0, L"BUTTON", L"OK",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        sx(kOkX), sx(kOkY), sx(kOkW), sx(kOkH),
        hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kCtrlOkBtn)), instance_, nullptr);
    SendMessageW(ok_btn_, WM_SETFONT, reinterpret_cast<WPARAM>(btn_font_), TRUE);
    SetFocus(ok_btn_);
}

void AboutWindow::paint_window(HDC hdc) {
    RECT client{};
    GetClientRect(hwnd_, &client);
    FillRect(hdc, &client, reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));

    // Card superior azul-claro com borda sutil
    RECT card_rc{sx(kCardX), sx(kCardY), sx(kCardX + kCardW), sx(kCardY + kCardH)};
    HPEN card_pen = CreatePen(PS_SOLID, 1, RGB(205, 224, 240));
    HGDIOBJ old_pen = SelectObject(hdc, card_pen);
    HGDIOBJ old_brush = SelectObject(hdc, card_brush_);
    const int radius = sx(10);
    RoundRect(hdc, card_rc.left, card_rc.top, card_rc.right, card_rc.bottom, radius, radius);
    SelectObject(hdc, old_brush);
    SelectObject(hdc, old_pen);
    DeleteObject(card_pen);

    // Ícone da aplicação (64x64 em 96 DPI)
    const int icon_px = sx(kIconSize);
    const int icon_x = sx(kCardX + 16);
    const int icon_y = sx(kCardY + (kCardH - kIconSize) / 2);
    if (app_icon_) {
        DrawIconEx(hdc, icon_x, icon_y, app_icon_, icon_px, icon_px, 0, nullptr, DI_NORMAL);
    }

    SetBkMode(hdc, TRANSPARENT);
    const int text_x = icon_x + icon_px + sx(18);
    const int text_right = card_rc.right - sx(16);

    // Título da aplicação
    HGDIOBJ old_font = SelectObject(hdc, title_font_);
    SetTextColor(hdc, RGB(22, 35, 48));
    RECT title_rc{text_x, sx(kCardY + 12), text_right, sx(kCardY + 42)};
    DrawTextW(hdc, kAppDisplayName, -1, &title_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    // Autor
    SelectObject(hdc, subtitle_font_);
    SetTextColor(hdc, RGB(90, 103, 116));
    RECT author_rc{text_x, sx(kCardY + 42), text_right, sx(kCardY + 62)};
    DrawTextW(
        hdc, kAppAuthorByline, -1, &author_rc,
        DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    // Versão + (Última Compilação: dd-mm-yyyy hh:mm:ss)
    const std::wstring ver_prefix = L"Versão: " + std::wstring(kAppVersion) + L" ";
    const std::wstring build_suffix = L"(Última Compilação: " + format_build_timestamp() + L")";

    SelectObject(hdc, version_font_);
    SetTextColor(hdc, RGB(10, 110, 138));
    RECT ver_rc{text_x, sx(kCardY + 64), text_right, sx(kCardY + 84)};
    DrawTextW(hdc, ver_prefix.c_str(), -1, &ver_rc, DT_LEFT | DT_SINGLELINE | DT_CALCRECT);
    DrawTextW(hdc, ver_prefix.c_str(), -1, &ver_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, subtitle_font_);
    SetTextColor(hdc, RGB(90, 103, 116));
    RECT build_rc{ver_rc.right + sx(2), sx(kCardY + 64), text_right, sx(kCardY + 84)};
    DrawTextW(hdc, build_suffix.c_str(), -1, &build_rc, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    // Título da seção de histórico
    SelectObject(hdc, section_font_);
    SetTextColor(hdc, RGB(20, 20, 20));
    RECT sec_rc{sx(kMargin), sx(kSectionY), sx(kClientW - kMargin), sx(kSectionY + 20)};
    DrawTextW(
        hdc, L"Histórico de Atualizações (mais recentes primeiro):", -1, &sec_rc,
        DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

    SelectObject(hdc, old_font);
}

LRESULT CALLBACK AboutWindow::wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AboutWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<AboutWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<AboutWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handle_message(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT AboutWindow::handle_message(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            create_controls();
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd_, &ps);
            paint_window(hdc);
            EndPaint(hwnd_, &ps);
            return 0;
        }

        case WM_CTLCOLORSTATIC:
            if (reinterpret_cast<HWND>(lp) == history_edit_ && edit_brush_) {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, RGB(32, 36, 40));
                SetBkColor(hdc, RGB(251, 251, 251));
                return reinterpret_cast<LRESULT>(edit_brush_);
            }
            break;

        case WM_DRAWITEM: {
            const auto* dis = reinterpret_cast<const DRAWITEMSTRUCT*>(lp);
            if (dis && dis->CtlID == kCtrlOkBtn) {
                const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
                const bool focused = (dis->itemState & ODS_FOCUS) != 0;
                const COLORREF bg = pressed ? RGB(0, 86, 116) : RGB(0, 108, 144);
                HBRUSH br = CreateSolidBrush(bg);
                HPEN pen = CreatePen(PS_SOLID, 1, bg);
                HGDIOBJ old_br = SelectObject(dis->hDC, br);
                HGDIOBJ old_pen = SelectObject(dis->hDC, pen);
                const int r = sx(6);
                RoundRect(
                    dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right,
                    dis->rcItem.bottom, r, r);
                SelectObject(dis->hDC, old_br);
                SelectObject(dis->hDC, old_pen);
                DeleteObject(br);
                DeleteObject(pen);

                if (focused) {
                    RECT focus_rc = dis->rcItem;
                    InflateRect(&focus_rc, -sx(3), -sx(3));
                    DrawFocusRect(dis->hDC, &focus_rc);
                }

                SetBkMode(dis->hDC, TRANSPARENT);
                SetTextColor(dis->hDC, RGB(255, 255, 255));
                HGDIOBJ old_f = SelectObject(dis->hDC, btn_font_);
                RECT txt_rc = dis->rcItem;
                DrawTextW(dis->hDC, L"OK", -1, &txt_rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                SelectObject(dis->hDC, old_f);
                return TRUE;
            }
            break;
        }

        case DM_GETDEFID:
            return MAKELONG(kCtrlOkBtn, DC_HASDEFID);

        case WM_COMMAND:
            if (LOWORD(wp) == kCtrlOkBtn || LOWORD(wp) == IDCANCEL || LOWORD(wp) == IDOK) {
                close();
                return 0;
            }
            break;

        case WM_DPICHANGED: {
            const UINT new_dpi = HIWORD(wp);
            if (new_dpi > 0) {
                dpi_ = new_dpi;
            }
            recreate_resources();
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

        case WM_CLOSE:
            close();
            return 0;

        case WM_NCDESTROY: {
            auto del_font = [](HFONT& f) {
                if (f) {
                    DeleteObject(f);
                    f = nullptr;
                }
            };
            del_font(title_font_);
            del_font(subtitle_font_);
            del_font(version_font_);
            del_font(section_font_);
            del_font(mono_font_);
            del_font(btn_font_);
            if (app_icon_) {
                DestroyIcon(app_icon_);
                app_icon_ = nullptr;
            }
            if (card_brush_) {
                DeleteObject(card_brush_);
                card_brush_ = nullptr;
            }
            if (edit_brush_) {
                DeleteObject(edit_brush_);
                edit_brush_ = nullptr;
            }
            history_edit_ = nullptr;
            ok_btn_ = nullptr;
            hwnd_ = nullptr;
            return 0;
        }

        default:
            break;
    }

    return DefWindowProcW(hwnd_, msg, wp, lp);
}

}  // namespace altulanzi
