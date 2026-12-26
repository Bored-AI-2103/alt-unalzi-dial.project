/*
================================================================================
 NOME DO ARQUIVO : hotkey_control.cpp
 DESCRIÇÃO       : Implementação do controle Win32 de captura de atalhos de
                   teclado ao vivo (Ctrl/Alt/Shift/Win + tecla) e seletor popup
                   de funções de mídia e sistema do Windows.
 SAÍDA DE DADOS  : Atualiza ActionSpec e exibe rótulo formatado em pt-BR.
 SAÍDA DE ERROS  : Teclas puramente modificadoras não sobrescrevem o valor atual.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com captura via SetWindowSubclass e menu popup de mídia.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Implementado reposition() para reescalar EDIT e botão em mudanças
          de DPI entre monitores (Wave 7).
          Linhas afetadas: 92-109.
================================================================================
*/

#include "hotkey_control.h"

#include <commctrl.h>

namespace altulanzi {

namespace {

constexpr UINT_PTR kSubclassId = 4201;

enum MenuPresetId : UINT {
    kPresetNone = 1,
    kPresetVolUp,
    kPresetVolDown,
    kPresetMute,
    kPresetPlayPause,
    kPresetStop,
    kPresetNext,
    kPresetPrev,
    kPresetLockScreen,
    kPresetCaptureFocus,
};

bool is_modifier_vk(WPARAM vk) {
    return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL ||
           vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU ||
           vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT ||
           vk == VK_LWIN || vk == VK_RWIN;
}

uint8_t read_current_modifiers() {
    uint8_t mods = 0;
    if (GetKeyState(VK_CONTROL) & 0x8000) mods |= kModCtrl;
    if (GetKeyState(VK_MENU) & 0x8000) mods |= kModAlt;
    if (GetKeyState(VK_SHIFT) & 0x8000) mods |= kModShift;
    if ((GetKeyState(VK_LWIN) & 0x8000) || (GetKeyState(VK_RWIN) & 0x8000)) mods |= kModWin;
    return mods;
}

}  // namespace

ActionPickerControl::~ActionPickerControl() {
    if (edit_) {
        RemoveWindowSubclass(edit_, &ActionPickerControl::edit_subclass_proc, kSubclassId);
    }
}

void ActionPickerControl::create(
    HWND parent,
    HINSTANCE instance,
    HFONT font,
    int x,
    int y,
    int width,
    int height,
    int menu_btn_id,
    bool enabled) {
    parent_ = parent;
    menu_btn_id_ = menu_btn_id;
    enabled_ = enabled;

    const int btn_w = height + 2;
    const int edit_w = (width > btn_w + 20) ? (width - btn_w - 2) : width;

    edit_ = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_READONLY | ES_AUTOHSCROLL,
        x, y, edit_w, height, parent, nullptr, instance, nullptr);
    SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

    btn_ = CreateWindowExW(
        0, L"BUTTON", L"\u25BE",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        x + edit_w + 2, y, btn_w, height, parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(menu_btn_id)), instance, nullptr);
    SendMessageW(btn_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

    if (!enabled_) {
        EnableWindow(edit_, FALSE);
        EnableWindow(btn_, FALSE);
    } else {
        SetWindowSubclass(
            edit_, &ActionPickerControl::edit_subclass_proc, kSubclassId,
            reinterpret_cast<DWORD_PTR>(this));
    }

    refresh_text();
}

void ActionPickerControl::reposition(int x, int y, int width, int height, HFONT font) {
    const int btn_w = height + 2;
    const int edit_w = (width > btn_w + 20) ? (width - btn_w - 2) : width;

    if (edit_) {
        SetWindowPos(edit_, nullptr, x, y, edit_w, height, SWP_NOZORDER | SWP_NOACTIVATE);
        if (font) {
            SendMessageW(edit_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
    }
    if (btn_) {
        SetWindowPos(btn_, nullptr, x + edit_w + 2, y, btn_w, height, SWP_NOZORDER | SWP_NOACTIVATE);
        if (font) {
            SendMessageW(btn_, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }
    }
}

void ActionPickerControl::set_action(const ActionSpec& action) {
    action_ = enabled_ ? action : ActionSpec{};
    refresh_text();
}

void ActionPickerControl::refresh_text() {
    if (!edit_) return;
    if (!enabled_) {
        SetWindowTextW(edit_, L"Não suportado");
        return;
    }
    if (focused_) {
        const std::wstring current = format_action_display(action_);
        SetWindowTextW(edit_, (L"[Pressione tecla...] " + current).c_str());
        return;
    }
    SetWindowTextW(edit_, format_action_display(action_).c_str());
}

bool ActionPickerControl::handle_key_capture(WPARAM vk) {
    if (!enabled_ || vk == 0 || vk > 0xFF) {
        return false;
    }

    // Teclas de mídia nativas pressionadas no teclado já mapeiam para o ActionKind correspondente
    switch (vk) {
        case VK_VOLUME_UP:
            action_ = ActionSpec{ActionKind::MediaVolumeUp, 0, 0};
            refresh_text();
            return true;
        case VK_VOLUME_DOWN:
            action_ = ActionSpec{ActionKind::MediaVolumeDown, 0, 0};
            refresh_text();
            return true;
        case VK_VOLUME_MUTE:
            action_ = ActionSpec{ActionKind::MediaMute, 0, 0};
            refresh_text();
            return true;
        case VK_MEDIA_PLAY_PAUSE:
            action_ = ActionSpec{ActionKind::MediaPlayPause, 0, 0};
            refresh_text();
            return true;
        case VK_MEDIA_STOP:
            action_ = ActionSpec{ActionKind::MediaStop, 0, 0};
            refresh_text();
            return true;
        case VK_MEDIA_NEXT_TRACK:
            action_ = ActionSpec{ActionKind::MediaNext, 0, 0};
            refresh_text();
            return true;
        case VK_MEDIA_PREV_TRACK:
            action_ = ActionSpec{ActionKind::MediaPrev, 0, 0};
            refresh_text();
            return true;
        default:
            break;
    }

    if (is_modifier_vk(vk)) {
        return true;  // Aguarda tecla principal
    }

    const uint8_t mods = read_current_modifiers();

    // Esc sem modificadores apenas sai do modo de captura
    if (vk == VK_ESCAPE && mods == 0) {
        SetFocus(parent_);
        return true;
    }

    // Backspace ou Delete sem modificadores limpa a ação
    if ((vk == VK_BACK || vk == VK_DELETE) && mods == 0) {
        action_ = ActionSpec{};
        refresh_text();
        return true;
    }

    action_ = ActionSpec{ActionKind::Hotkey, mods, static_cast<uint16_t>(vk)};
    refresh_text();
    return true;
}

void ActionPickerControl::open_preset_menu() {
    if (!enabled_ || !btn_) return;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    AppendMenuW(menu, MF_STRING, kPresetNone, L"(Nenhuma ação)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kPresetVolUp, L"Mídia: Volume +");
    AppendMenuW(menu, MF_STRING, kPresetVolDown, L"Mídia: Volume -");
    AppendMenuW(menu, MF_STRING, kPresetMute, L"Mídia: Mutar Áudio");
    AppendMenuW(menu, MF_STRING, kPresetPlayPause, L"Mídia: Play / Pause");
    AppendMenuW(menu, MF_STRING, kPresetStop, L"Mídia: Parar");
    AppendMenuW(menu, MF_STRING, kPresetNext, L"Mídia: Próxima Faixa");
    AppendMenuW(menu, MF_STRING, kPresetPrev, L"Mídia: Faixa Anterior");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kPresetLockScreen, L"Sistema: Bloquear Tela");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kPresetCaptureFocus, L"Capturar atalho do teclado...");

    RECT rc{};
    GetWindowRect(btn_, &rc);
    const UINT cmd = TrackPopupMenuEx(
        menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, rc.left, rc.bottom, parent_, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
        case kPresetNone: set_action({}); break;
        case kPresetVolUp: set_action({ActionKind::MediaVolumeUp, 0, 0}); break;
        case kPresetVolDown: set_action({ActionKind::MediaVolumeDown, 0, 0}); break;
        case kPresetMute: set_action({ActionKind::MediaMute, 0, 0}); break;
        case kPresetPlayPause: set_action({ActionKind::MediaPlayPause, 0, 0}); break;
        case kPresetStop: set_action({ActionKind::MediaStop, 0, 0}); break;
        case kPresetNext: set_action({ActionKind::MediaNext, 0, 0}); break;
        case kPresetPrev: set_action({ActionKind::MediaPrev, 0, 0}); break;
        case kPresetLockScreen: set_action({ActionKind::SystemLockScreen, 0, 0}); break;
        case kPresetCaptureFocus:
            if (edit_) SetFocus(edit_);
            break;
        default:
            break;
    }
}

LRESULT CALLBACK ActionPickerControl::edit_subclass_proc(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR /*uid*/, DWORD_PTR ref_data) {
    auto* self = reinterpret_cast<ActionPickerControl*>(ref_data);
    if (!self) {
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    switch (msg) {
        case WM_GETDLGCODE:
            return DLGC_WANTALLKEYS | DLGC_WANTARROWS;

        case WM_SETFOCUS:
            self->focused_ = true;
            self->refresh_text();
            HideCaret(hwnd);
            return 0;

        case WM_KILLFOCUS:
            self->focused_ = false;
            self->refresh_text();
            return DefSubclassProc(hwnd, msg, wp, lp);

        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (self->handle_key_capture(wp)) {
                return 0;
            }
            break;

        case WM_CHAR:
        case WM_SYSCHAR:
        case WM_DEADCHAR:
        case WM_SYSDEADCHAR:
            return 0;  // Suprime bipe do sistema ao capturar teclas em EDIT readonly

        case WM_LBUTTONDOWN:
            SetFocus(hwnd);
            return 0;

        default:
            break;
    }

    return DefSubclassProc(hwnd, msg, wp, lp);
}

}  // namespace altulanzi
