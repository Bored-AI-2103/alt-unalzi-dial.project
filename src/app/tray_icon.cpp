/*
================================================================================
 NOME DO ARQUIVO : tray_icon.cpp
 DESCRIÇÃO       : Implementação do ícone na traybar Win32 (Shell_NotifyIconW)
                   e do menu de contexto com opções Configurar e Sair.
 SAÍDA DE DADOS  : Mensagens WM_COMMAND (kCmdTrayConfigure / kCmdTrayExit).
 SAÍDA DE ERROS  : Retorno booleano seguro quando a bandeja está indisponível.
 VERSÃO ATUAL    : 1.6
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com Shell_NotifyIconW e menu popup pt-BR.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Carregamento do ícone dedicado da traybar (kResIdTrayIcon /
          visual-identity/ulanzi-dial-tray.ico) com fallback para kResIdAppIcon.
          Linhas afetadas: 47-55.
 [v1.2] - Ajustada flag do TrackPopupMenuEx para TPM_LEFTBUTTON alinhada à
          ativação do menu pelo botão esquerdo (Wave 2).
          Linhas afetadas: 132-136.
 [v1.3] - Habilitadas flags TPM_LEFTBUTTON | TPM_RIGHTBUTTON para seleção de
          itens tanto com botão esquerdo quanto direito (Wave 5).
          Linhas afetadas: 133-138.
 [v1.4] - Ancorado o menu fora da área da barra de tarefas usando MonitorInfo
          (rcWork) e SHAppBarMessage para nunca cobrir a taskbar (Wave 7).
          Linhas afetadas: 118-165.
 [v1.5] - Adicionada opção "About..." no menu da traybar (Wave 8).
          Linhas afetadas: 130-136.
 [v1.6] - Padronizado nome "Alt-UlanziDial" e item "About", e refinada detecção
          da borda da taskbar por monitor comparando rcWork vs rcMonitor.
          Linhas afetadas: 130-185.
================================================================================
*/

#include "tray_icon.h"

#include "app_constants.h"

#include <shellapi.h>

#include <algorithm>
#include <cwchar>

namespace altulanzi {

namespace {

constexpr UINT kTrayIconUid = 1;

void copy_tooltip(wchar_t* dst, size_t cap, const std::wstring& src) {
    if (cap == 0) return;
    const size_t n = std::min(src.size(), cap - 1);
    std::wmemcpy(dst, src.data(), n);
    dst[n] = L'\0';
}

}  // namespace

TrayIcon::~TrayIcon() {
    destroy();
}

bool TrayIcon::create(HWND hwnd, HINSTANCE instance, const std::wstring& tooltip) {
    hwnd_ = hwnd;
    instance_ = instance;
    tooltip_ = tooltip;

    if (!icon_) {
        const int cx = GetSystemMetrics(SM_CXSMICON);
        const int cy = GetSystemMetrics(SM_CYSMICON);
        icon_ = static_cast<HICON>(LoadImageW(
            instance_, MAKEINTRESOURCEW(kResIdTrayIcon), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
        if (!icon_) {
            icon_ = static_cast<HICON>(LoadImageW(
                instance_, MAKEINTRESOURCEW(kResIdAppIcon), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
        }
        if (!icon_) {
            icon_ = LoadIconW(nullptr, IDI_APPLICATION);
        }
    }

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = kTrayIconUid;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = kWmTrayCallback;
    nid.hIcon = icon_;
    copy_tooltip(nid.szTip, sizeof(nid.szTip) / sizeof(nid.szTip[0]), tooltip_);

    added_ = (Shell_NotifyIconW(NIM_ADD, &nid) == TRUE);
    return added_;
}

bool TrayIcon::recreate() {
    if (!hwnd_) return false;
    added_ = false;
    return create(hwnd_, instance_, tooltip_);
}

void TrayIcon::set_tooltip(const std::wstring& tooltip) {
    tooltip_ = tooltip;
    if (!added_ || !hwnd_) return;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd_;
    nid.uID = kTrayIconUid;
    nid.uFlags = NIF_TIP;
    copy_tooltip(nid.szTip, sizeof(nid.szTip) / sizeof(nid.szTip[0]), tooltip_);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayIcon::destroy() {
    if (added_ && hwnd_) {
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = hwnd_;
        nid.uID = kTrayIconUid;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        added_ = false;
    }
    if (icon_) {
        DestroyIcon(icon_);
        icon_ = nullptr;
    }
}

void TrayIcon::show_context_menu(const std::wstring& status_text) const {
    if (!hwnd_) return;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    const std::wstring header = std::wstring(kAppDisplayName) + L" — " + status_text;
    AppendMenuW(menu, MF_STRING | MF_DISABLED | MF_GRAYED, 0, header.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdTrayConfigure, L"Configurar...");
    AppendMenuW(menu, MF_STRING, kCmdTrayAbout, L"About");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kCmdTrayExit, L"Sair");
    SetMenuDefaultItem(menu, kCmdTrayConfigure, FALSE);

    POINT pt{};
    GetCursorPos(&pt);

    int x = pt.x;
    int y = pt.y;
    UINT align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN;

    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon && GetMonitorInfoW(mon, &mi)) {
        const RECT& work = mi.rcWork;
        const RECT& full = mi.rcMonitor;

        // Detecta a borda da barra de tarefas diretamente no monitor onde o clique ocorreu
        const bool bar_top = (work.top > full.top);
        const bool bar_bottom = (work.bottom < full.bottom);
        const bool bar_left = (work.left > full.left);
        const bool bar_right = (work.right < full.right);

        if (bar_top && pt.y <= work.top) {
            y = work.top;
            align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_TOPALIGN;
        } else if (bar_left && pt.x <= work.left) {
            x = work.left;
            y = std::clamp<LONG>(pt.y, work.top, work.bottom);
            align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN;
        } else if (bar_right && pt.x >= work.right) {
            x = work.right;
            y = std::clamp<LONG>(pt.y, work.top, work.bottom);
            align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RIGHTALIGN | TPM_TOPALIGN;
        } else if (bar_bottom && pt.y >= work.bottom) {
            y = work.bottom;
            align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN;
        } else {
            // Fallback para taskbar em auto-hide (work == full) ou flyout de ícones ocultos
            APPBARDATA abd{};
            abd.cbSize = sizeof(abd);
            const bool has_bar = (SHAppBarMessage(ABM_GETTASKBARPOS, &abd) != 0);
            if (has_bar && PtInRect(&abd.rc, pt)) {
                if (abd.uEdge == ABE_TOP) {
                    y = abd.rc.bottom;
                    align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_TOPALIGN;
                } else if (abd.uEdge == ABE_LEFT) {
                    x = abd.rc.right;
                    align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_LEFTALIGN | TPM_TOPALIGN;
                } else if (abd.uEdge == ABE_RIGHT) {
                    x = abd.rc.left;
                    align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_RIGHTALIGN | TPM_TOPALIGN;
                } else {
                    y = abd.rc.top;
                    align_flags = TPM_LEFTBUTTON | TPM_RIGHTBUTTON | TPM_BOTTOMALIGN;
                }
            } else {
                x = std::clamp<LONG>(pt.x, work.left, work.right);
                y = std::clamp<LONG>(pt.y, work.top, work.bottom);
            }
        }
    }

    SetForegroundWindow(hwnd_);
    TrackPopupMenuEx(menu, align_flags, x, y, hwnd_, nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);

    DestroyMenu(menu);
}

}  // namespace altulanzi
