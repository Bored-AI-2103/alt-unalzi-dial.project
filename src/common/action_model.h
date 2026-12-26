/*
================================================================================
 NOME DO ARQUIVO : action_model.h
 DESCRIÇÃO       : Modelo de dados das ações configuráveis, mapeamento dos 10
                   comandos do Ulanzi Dial, formatação amigável e serialização
                   em arquivo INI.
 SAÍDA DE DADOS  : Estruturas ActionSpec, ButtonConfig, AppConfig e INI UTF-8.
 SAÍDA DE ERROS  : Fallback seguro para configuração padrão se INI ausente ou
                   corrompido; retorno bool em operações de leitura/gravação.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com modelo de 10 botões, ações de mídia/sistema/atalho
          e persistência INI.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace altulanzi {

constexpr size_t kDialButtonCount = 10;

// Flags de modificadores para ActionKind::Hotkey
constexpr uint8_t kModCtrl = 1u << 0;
constexpr uint8_t kModAlt = 1u << 1;
constexpr uint8_t kModShift = 1u << 2;
constexpr uint8_t kModWin = 1u << 3;

enum class ActionKind : uint8_t {
    None = 0,
    Hotkey,
    MediaVolumeUp,
    MediaVolumeDown,
    MediaMute,
    MediaPlayPause,
    MediaStop,
    MediaNext,
    MediaPrev,
    SystemLockScreen,
};

struct ActionSpec {
    ActionKind kind = ActionKind::None;
    uint8_t modifiers = 0;  // Combinação de kModCtrl/Alt/Shift/Win (apenas Hotkey)
    uint16_t vk = 0;        // Código virtual Win32 VK_* (apenas Hotkey)

    bool operator==(const ActionSpec& other) const = default;
    bool is_empty() const { return kind == ActionKind::None; }
};

struct ButtonConfig {
    uint8_t func_id = 0;
    std::wstring label;
    bool supports_long_press = false;
    bool is_rotation = false;
    ActionSpec short_action;
    ActionSpec long_action;
};

struct AppConfig {
    uint32_t long_press_ms = 600;
    std::wstring manual_mac_address;
    std::array<ButtonConfig, kDialButtonCount> buttons;
};

// Retorna a configuração padrão de fábrica (espelhando ulanzi_dial.py).
AppConfig make_default_config();

// Busca o índice (0..9) de um func_id (0x01..0x0A), ou -1 se inválido.
int find_button_index(uint8_t func_id);

// Formata um código de tecla virtual Win32 (VK_*) em nome legível (ex.: "F5", "Enter", "C").
std::wstring format_vk_name(uint16_t vk);

// Formata uma ActionSpec para exibição na interface em pt-BR.
std::wstring format_action_display(const ActionSpec& action);

// Serializa uma ActionSpec em formato compacto estável para INI (ex.: "hotkey:1:67", "media_mute").
std::string serialize_action(const ActionSpec& action);

// Converte uma string do INI de volta para ActionSpec (retorna None se inválida).
ActionSpec deserialize_action(std::string_view token);

// Serializa o AppConfig completo para texto INI UTF-8.
std::string serialize_config_ini(const AppConfig& cfg);

// Carrega um texto INI UTF-8 aplicando sobre os padrões de fábrica.
AppConfig deserialize_config_ini(std::string_view ini_text);

// Carrega config.ini do disco (retorna padrão caso não exista).
AppConfig load_config_file(const std::filesystem::path& path);

// Grava config.ini no disco criando diretórios pai se necessário.
bool save_config_file(const std::filesystem::path& path, const AppConfig& cfg);

}  // namespace altulanzi
