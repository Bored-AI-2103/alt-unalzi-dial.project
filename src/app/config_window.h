/*
================================================================================
 NOME DO ARQUIVO : config_window.h
 DESCRIÇÃO       : Janela Win32 de configuração dos 10 botões/giros do Ulanzi
                   Dial (rótulos editáveis, ações curtas/longas, tempo de toque
                   longo, autostart com Windows e status BLE).
 SAÍDA DE DADOS  : Callback on_save com AppConfig atualizado e flag de autostart.
 SAÍDA DE ERROS  : Validação de campos com ajuste seguro de limites.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial da janela de configuração DPI-aware em pt-BR.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionado suporte a WM_DPICHANGED com relayout dinâmico de controles
          e fontes entre monitores (Wave 7).
          Linhas afetadas: 52-72.
================================================================================
*/

#pragma once

#include "action_model.h"
#include "ble_client.h"
#include "hotkey_control.h"

#include <windows.h>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace altulanzi {

class ConfigWindow {
public:
    using SaveCallback = std::function<void(const AppConfig&, bool autostart_enabled)>;
    using ReconnectCallback = std::function<void()>;

    ConfigWindow() = default;
    ~ConfigWindow();

    ConfigWindow(const ConfigWindow&) = delete;
    ConfigWindow& operator=(const ConfigWindow&) = delete;

    // Abre a janela (ou traz para frente se já estiver aberta).
    void show(
        HINSTANCE instance,
        const AppConfig& current_config,
        bool autostart_enabled,
        const BleStatusInfo& ble_status,
        SaveCallback on_save,
        ReconnectCallback on_reconnect);

    // Fecha e destrói a janela de configuração (sem encerrar o app).
    void close();

    // Atualiza o indicador de status BLE se a janela estiver aberta.
    void update_ble_status(const BleStatusInfo& status);

    bool is_open() const { return hwnd_ != nullptr; }
    HWND handle() const { return hwnd_; }

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(UINT msg, WPARAM wp, LPARAM lp);

    struct LayoutItem {
        HWND hwnd = nullptr;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        bool bold = false;
    };

    void create_controls();
    void recreate_fonts();
    void relayout_controls();
    void load_into_controls(const AppConfig& cfg, bool autostart);
    AppConfig read_from_controls() const;
    int sx(int px) const;

    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    HFONT font_ = nullptr;
    HFONT bold_font_ = nullptr;
    UINT dpi_ = 96;

    AppConfig initial_config_{};
    bool initial_autostart_ = false;
    BleStatusInfo ble_status_{};
    SaveCallback on_save_;
    ReconnectCallback on_reconnect_;

    std::vector<LayoutItem> layout_items_;
    std::array<HWND, kDialButtonCount> label_edits_{};
    std::array<std::unique_ptr<ActionPickerControl>, kDialButtonCount> short_pickers_{};
    std::array<std::unique_ptr<ActionPickerControl>, kDialButtonCount> long_pickers_{};

    HWND long_press_edit_ = nullptr;
    HWND mac_edit_ = nullptr;
    HWND autostart_check_ = nullptr;
    HWND ble_status_label_ = nullptr;
};

}  // namespace altulanzi
