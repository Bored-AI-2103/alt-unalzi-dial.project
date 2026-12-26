/*
================================================================================
 NOME DO ARQUIVO : action_model.cpp
 DESCRIÇÃO       : Implementação do modelo de ações, padrões de fábrica do
                   Ulanzi Dial, formatação amigável em pt-BR e persistência INI.
 SAÍDA DE DADOS  : Texto INI UTF-8 e strings formatadas para a GUI.
 SAÍDA DE ERROS  : Validação defensiva com limites seguros e fallback padrão.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com defaults compatíveis com ulanzi_dial.py e parser INI.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#include "action_model.h"

#include "app_constants.h"
#include "tea_protocol.h"
#include "win_utils.h"

#include <windows.h>

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace altulanzi {

namespace {

ActionSpec make_hotkey(uint8_t mods, uint16_t vk) {
    return ActionSpec{ActionKind::Hotkey, mods, vk};
}

ActionSpec make_kind(ActionKind kind) {
    return ActionSpec{kind, 0, 0};
}

std::string trim_ascii(std::string_view sv) {
    size_t start = 0;
    while (start < sv.size() && (sv[start] == ' ' || sv[start] == '\t' || sv[start] == '\r' || sv[start] == '\n')) {
        ++start;
    }
    size_t end = sv.size();
    while (end > start && (sv[end - 1] == ' ' || sv[end - 1] == '\t' || sv[end - 1] == '\r' || sv[end - 1] == '\n')) {
        --end;
    }
    return std::string(sv.substr(start, end - start));
}

bool parse_uint32(std::string_view sv, uint32_t& out) {
    if (sv.empty()) {
        return false;
    }
    uint32_t val = 0;
    const auto* first = sv.data();
    const auto* last = sv.data() + sv.size();
    auto res = std::from_chars(first, last, val);
    if (res.ec != std::errc{} || res.ptr != last) {
        return false;
    }
    out = val;
    return true;
}

}  // namespace

AppConfig make_default_config() {
    AppConfig cfg;
    cfg.long_press_ms = kDefaultLongPressMs;
    cfg.buttons = {{
        {0x01, L"Superior Esquerda", true, false, make_kind(ActionKind::MediaPrev), {}},
        {0x02, L"Superior Meio", true, false, make_kind(ActionKind::MediaPlayPause),
         make_kind(ActionKind::SystemLockScreen)},
        {0x03, L"Superior Direita", true, false, make_kind(ActionKind::MediaNext), {}},
        {0x04, L"Lateral Esquerda Cima", true, false, make_hotkey(kModCtrl, 'V'), {}},
        {0x05, L"Lateral Direita Cima", true, false, make_hotkey(kModCtrl, 'Y'), {}},
        {0x06, L"Lateral Esquerda Baixo", true, false, make_hotkey(kModCtrl, 'C'), {}},
        {0x07, L"Clique do Dial", false, false, make_kind(ActionKind::MediaMute), {}},
        {0x08, L"Lateral Direita Baixo", true, false, make_hotkey(kModCtrl, 'Z'), {}},
        {0x09, L"Giro Anti-Horário", false, true, make_kind(ActionKind::MediaVolumeDown), {}},
        {0x0A, L"Giro Horário", false, true, make_kind(ActionKind::MediaVolumeUp), {}},
    }};
    return cfg;
}

int find_button_index(uint8_t func_id) {
    if (func_id >= 0x01 && func_id <= 0x0A) {
        return static_cast<int>(func_id - 0x01);
    }
    return -1;
}

std::wstring format_vk_name(uint16_t vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        return std::wstring(1, static_cast<wchar_t>(vk));
    }
    if (vk >= VK_F1 && vk <= VK_F24) {
        return L"F" + std::to_wstring(vk - VK_F1 + 1);
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) {
        return L"Num " + std::to_wstring(vk - VK_NUMPAD0);
    }

    switch (vk) {
        case VK_RETURN: return L"Enter";
        case VK_ESCAPE: return L"Esc";
        case VK_SPACE: return L"Espaço";
        case VK_TAB: return L"Tab";
        case VK_BACK: return L"Backspace";
        case VK_DELETE: return L"Delete";
        case VK_INSERT: return L"Insert";
        case VK_HOME: return L"Home";
        case VK_END: return L"End";
        case VK_PRIOR: return L"PageUp";
        case VK_NEXT: return L"PageDown";
        case VK_LEFT: return L"Esquerda";
        case VK_RIGHT: return L"Direita";
        case VK_UP: return L"Cima";
        case VK_DOWN: return L"Baixo";
        case VK_SNAPSHOT: return L"PrintScreen";
        case VK_PAUSE: return L"Pause";
        case VK_CAPITAL: return L"CapsLock";
        case VK_ADD: return L"Num +";
        case VK_SUBTRACT: return L"Num -";
        case VK_MULTIPLY: return L"Num *";
        case VK_DIVIDE: return L"Num /";
        case VK_OEM_PLUS: return L"+";
        case VK_OEM_MINUS: return L"-";
        case VK_OEM_COMMA: return L",";
        case VK_OEM_PERIOD: return L".";
        case VK_OEM_1: return L";";
        case VK_OEM_2: return L"/";
        case VK_OEM_3: return L"`";
        case VK_OEM_4: return L"[";
        case VK_OEM_5: return L"\\";
        case VK_OEM_6: return L"]";
        case VK_OEM_7: return L"'";
        default: break;
    }

    // Tenta obter nome pelo layout atual do teclado Win32
    UINT scan = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    if (scan != 0) {
        wchar_t buf[64] = {};
        if (GetKeyNameTextW(static_cast<LONG>(scan << 16), buf, 64) > 0) {
            return std::wstring(buf);
        }
    }

    wchar_t hex[16] = {};
    swprintf(hex, 16, L"VK_0x%02X", static_cast<unsigned>(vk));
    return hex;
}

std::wstring format_action_display(const ActionSpec& action) {
    switch (action.kind) {
        case ActionKind::None:
            return L"(Nenhuma)";
        case ActionKind::MediaVolumeUp:
            return L"Mídia: Volume +";
        case ActionKind::MediaVolumeDown:
            return L"Mídia: Volume -";
        case ActionKind::MediaMute:
            return L"Mídia: Mutar Áudio";
        case ActionKind::MediaPlayPause:
            return L"Mídia: Play / Pause";
        case ActionKind::MediaStop:
            return L"Mídia: Parar";
        case ActionKind::MediaNext:
            return L"Mídia: Próxima Faixa";
        case ActionKind::MediaPrev:
            return L"Mídia: Faixa Anterior";
        case ActionKind::SystemLockScreen:
            return L"Sistema: Bloquear Tela";
        case ActionKind::Hotkey: {
            if (action.vk == 0) {
                return L"(Nenhuma)";
            }
            std::wstring out;
            if (action.modifiers & kModCtrl) out += L"Ctrl+";
            if (action.modifiers & kModAlt) out += L"Alt+";
            if (action.modifiers & kModShift) out += L"Shift+";
            if (action.modifiers & kModWin) out += L"Win+";
            out += format_vk_name(action.vk);
            return out;
        }
    }
    return L"(Nenhuma)";
}

std::string serialize_action(const ActionSpec& action) {
    switch (action.kind) {
        case ActionKind::None: return "none";
        case ActionKind::MediaVolumeUp: return "media_volume_up";
        case ActionKind::MediaVolumeDown: return "media_volume_down";
        case ActionKind::MediaMute: return "media_mute";
        case ActionKind::MediaPlayPause: return "media_play_pause";
        case ActionKind::MediaStop: return "media_stop";
        case ActionKind::MediaNext: return "media_next";
        case ActionKind::MediaPrev: return "media_prev";
        case ActionKind::SystemLockScreen: return "system_lock_screen";
        case ActionKind::Hotkey: {
            if (action.vk == 0) {
                return "none";
            }
            return "hotkey:" + std::to_string(action.modifiers) + ":" + std::to_string(action.vk);
        }
    }
    return "none";
}

ActionSpec deserialize_action(std::string_view token) {
    const std::string t = trim_ascii(token);
    if (t.empty() || t == "none") return {};
    if (t == "media_volume_up") return make_kind(ActionKind::MediaVolumeUp);
    if (t == "media_volume_down") return make_kind(ActionKind::MediaVolumeDown);
    if (t == "media_mute") return make_kind(ActionKind::MediaMute);
    if (t == "media_play_pause") return make_kind(ActionKind::MediaPlayPause);
    if (t == "media_stop") return make_kind(ActionKind::MediaStop);
    if (t == "media_next") return make_kind(ActionKind::MediaNext);
    if (t == "media_prev") return make_kind(ActionKind::MediaPrev);
    if (t == "system_lock_screen") return make_kind(ActionKind::SystemLockScreen);

    constexpr std::string_view kPrefix = "hotkey:";
    if (t.starts_with(kPrefix)) {
        const std::string_view rest = std::string_view(t).substr(kPrefix.size());
        const size_t colon = rest.find(':');
        if (colon != std::string_view::npos) {
            uint32_t mods = 0;
            uint32_t vk = 0;
            if (parse_uint32(rest.substr(0, colon), mods) &&
                parse_uint32(rest.substr(colon + 1), vk) &&
                vk > 0 && vk <= 0xFF) {
                return make_hotkey(static_cast<uint8_t>(mods & 0x0Fu), static_cast<uint16_t>(vk));
            }
        }
    }
    return {};
}

std::string serialize_config_ini(const AppConfig& cfg) {
    std::ostringstream oss;
    oss << "[General]\n";
    oss << "long_press_ms=" << std::clamp(cfg.long_press_ms, kMinLongPressMs, kMaxLongPressMs) << "\n";
    oss << "manual_mac_address=" << wide_to_utf8(cfg.manual_mac_address) << "\n\n";

    for (const auto& btn : cfg.buttons) {
        char sec[32] = {};
        std::snprintf(sec, sizeof(sec), "[Button_0x%02X]\n", static_cast<unsigned>(btn.func_id));
        oss << sec;
        // Sanitiza quebras de linha nos rótulos
        std::string label_utf8 = wide_to_utf8(btn.label);
        std::replace(label_utf8.begin(), label_utf8.end(), '\r', ' ');
        std::replace(label_utf8.begin(), label_utf8.end(), '\n', ' ');
        oss << "label=" << label_utf8 << "\n";
        oss << "short=" << serialize_action(btn.short_action) << "\n";
        if (btn.supports_long_press) {
            oss << "long=" << serialize_action(btn.long_action) << "\n";
        }
        oss << "\n";
    }
    return oss.str();
}

AppConfig deserialize_config_ini(std::string_view ini_text) {
    AppConfig cfg = make_default_config();
    std::string current_section;

    size_t pos = 0;
    while (pos < ini_text.size()) {
        size_t nl = ini_text.find('\n', pos);
        if (nl == std::string_view::npos) {
            nl = ini_text.size();
        }
        std::string line = trim_ascii(ini_text.substr(pos, nl - pos));
        pos = nl + 1;

        if (line.empty() || line[0] == ';' || line[0] == '#') {
            continue;
        }
        if (line.front() == '[' && line.back() == ']') {
            current_section = trim_ascii(std::string_view(line).substr(1, line.size() - 2));
            continue;
        }

        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            continue;
        }
        const std::string key = trim_ascii(std::string_view(line).substr(0, eq));
        const std::string val = trim_ascii(std::string_view(line).substr(eq + 1));

        if (current_section == "General") {
            if (key == "long_press_ms") {
                uint32_t ms = 0;
                if (parse_uint32(val, ms)) {
                    cfg.long_press_ms = std::clamp(ms, kMinLongPressMs, kMaxLongPressMs);
                }
            } else if (key == "manual_mac_address") {
                cfg.manual_mac_address = utf8_to_wide(val);
            }
        } else if (current_section.starts_with("Button_0x") && current_section.size() == 11) {
            unsigned id = 0;
            if (std::sscanf(current_section.c_str(), "Button_0x%X", &id) == 1) {
                const int idx = find_button_index(static_cast<uint8_t>(id));
                if (idx >= 0) {
                    auto& btn = cfg.buttons[static_cast<size_t>(idx)];
                    if (key == "label" && !val.empty()) {
                        btn.label = utf8_to_wide(val);
                    } else if (key == "short") {
                        btn.short_action = deserialize_action(val);
                    } else if (key == "long" && btn.supports_long_press) {
                        btn.long_action = deserialize_action(val);
                    }
                }
            }
        }
    }
    return cfg;
}

AppConfig load_config_file(const std::filesystem::path& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs.is_open()) {
        return make_default_config();
    }
    std::ostringstream buffer;
    buffer << ifs.rdbuf();
    return deserialize_config_ini(buffer.str());
}

bool save_config_file(const std::filesystem::path& path, const AppConfig& cfg) {
    std::error_code ec;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), ec);
    }
    std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) {
        return false;
    }
    const std::string data = serialize_config_ini(cfg);
    ofs.write(data.data(), static_cast<std::streamsize>(data.size()));
    return ofs.good();
}

}  // namespace altulanzi
