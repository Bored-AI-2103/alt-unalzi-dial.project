/*
================================================================================
 NOME DO ARQUIVO : action_executor.cpp
 DESCRIÇÃO       : Implementação do executor Win32 de ações (atalhos de teclado,
                   controles de mídia e bloqueio de tela via LockWorkStation).
 SAÍDA DE DADOS  : Eventos SendInput enviados à fila de entrada do Windows.
 SAÍDA DE ERROS  : Retorna false quando a ação é None ou falha no Win32.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com SendInput atômico e tratamento de teclas estendidas.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#include "action_executor.h"

#include <windows.h>

#include <vector>

namespace altulanzi {

namespace {

bool is_extended_vk(uint16_t vk) {
    switch (vk) {
        case VK_RCONTROL:
        case VK_RMENU:
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case VK_NUMLOCK:
        case VK_CANCEL:
        case VK_SNAPSHOT:
        case VK_DIVIDE:
        case VK_LWIN:
        case VK_RWIN:
        case VK_APPS:
        case VK_VOLUME_MUTE:
        case VK_VOLUME_DOWN:
        case VK_VOLUME_UP:
        case VK_MEDIA_NEXT_TRACK:
        case VK_MEDIA_PREV_TRACK:
        case VK_MEDIA_STOP:
        case VK_MEDIA_PLAY_PAUSE:
            return true;
        default:
            return false;
    }
}

INPUT make_key_input(uint16_t vk, bool key_up) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = 0;
    if (is_extended_vk(vk)) {
        in.ki.dwFlags |= KEYEVENTF_EXTENDEDKEY;
    }
    if (key_up) {
        in.ki.dwFlags |= KEYEVENTF_KEYUP;
    }
    return in;
}

bool send_vk_tap(uint16_t vk) {
    INPUT seq[2] = {
        make_key_input(vk, false),
        make_key_input(vk, true),
    };
    return SendInput(2, seq, sizeof(INPUT)) == 2;
}

bool send_hotkey(uint8_t modifiers, uint16_t vk) {
    if (vk == 0) {
        return false;
    }

    std::vector<uint16_t> mod_vks;
    if (modifiers & kModCtrl) mod_vks.push_back(VK_CONTROL);
    if (modifiers & kModAlt) mod_vks.push_back(VK_MENU);
    if (modifiers & kModShift) mod_vks.push_back(VK_SHIFT);
    if (modifiers & kModWin) mod_vks.push_back(VK_LWIN);

    std::vector<INPUT> inputs;
    inputs.reserve(mod_vks.size() * 2 + 2);

    for (uint16_t m : mod_vks) {
        inputs.push_back(make_key_input(m, false));
    }
    inputs.push_back(make_key_input(vk, false));
    inputs.push_back(make_key_input(vk, true));
    for (auto it = mod_vks.rbegin(); it != mod_vks.rend(); ++it) {
        inputs.push_back(make_key_input(*it, true));
    }

    const UINT sent = SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    return sent == inputs.size();
}

}  // namespace

bool execute_action(const ActionSpec& action) {
    switch (action.kind) {
        case ActionKind::None:
            return false;
        case ActionKind::Hotkey:
            return send_hotkey(action.modifiers, action.vk);
        case ActionKind::MediaVolumeUp:
            return send_vk_tap(VK_VOLUME_UP);
        case ActionKind::MediaVolumeDown:
            return send_vk_tap(VK_VOLUME_DOWN);
        case ActionKind::MediaMute:
            return send_vk_tap(VK_VOLUME_MUTE);
        case ActionKind::MediaPlayPause:
            return send_vk_tap(VK_MEDIA_PLAY_PAUSE);
        case ActionKind::MediaStop:
            return send_vk_tap(VK_MEDIA_STOP);
        case ActionKind::MediaNext:
            return send_vk_tap(VK_MEDIA_NEXT_TRACK);
        case ActionKind::MediaPrev:
            return send_vk_tap(VK_MEDIA_PREV_TRACK);
        case ActionKind::SystemLockScreen:
            return LockWorkStation() != FALSE;
    }
    return false;
}

}  // namespace altulanzi
