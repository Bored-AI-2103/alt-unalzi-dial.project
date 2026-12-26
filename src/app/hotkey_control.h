/*
================================================================================
 NOME DO ARQUIVO : hotkey_control.h
 DESCRIÇÃO       : Controle Win32 interativo para captura de atalhos de teclado
                   ao vivo combinado com menu rápido de funções de mídia e
                   sistema do Windows.
 SAÍDA DE DADOS  : Valor ActionSpec configurado pelo usuário na GUI.
 SAÍDA DE ERROS  : Operações em controles desabilitados são ignoradas com segurança.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com subclasse de EDIT para captura de atalhos e botão
          dropdown para mídia/sistema.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionado método reposition() para suporte a WM_DPICHANGED (Wave 7).
          Linhas afetadas: 41-44.
================================================================================
*/

#pragma once

#include "action_model.h"

#include <windows.h>

namespace altulanzi {

class ActionPickerControl {
public:
    ActionPickerControl() = default;
    ~ActionPickerControl();

    ActionPickerControl(const ActionPickerControl&) = delete;
    ActionPickerControl& operator=(const ActionPickerControl&) = delete;

    // Cria o par [caixa de captura de atalho] + [botão ▾ de menu mídia/sistema].
    void create(
        HWND parent,
        HINSTANCE instance,
        HFONT font,
        int x,
        int y,
        int width,
        int height,
        int menu_btn_id,
        bool enabled);

    // Reposiciona o par [EDIT + botão ▾] e atualiza a fonte (ex.: WM_DPICHANGED).
    void reposition(int x, int y, int width, int height, HFONT font);

    // Define a ação exibida pelo controle.
    void set_action(const ActionSpec& action);

    // Retorna a ação atualmente configurada.
    ActionSpec action() const { return action_; }

    // Abre o menu rápido de funções de mídia/sistema/limpar (chamado ao clicar no botão ▾).
    void open_preset_menu();

    // Retorna o ID do botão dropdown para roteamento no WM_COMMAND da janela pai.
    int menu_button_id() const { return menu_btn_id_; }

    bool is_enabled() const { return enabled_; }

private:
    static LRESULT CALLBACK edit_subclass_proc(
        HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR uid, DWORD_PTR ref_data);

    void refresh_text();
    bool handle_key_capture(WPARAM vk);

    HWND parent_ = nullptr;
    HWND edit_ = nullptr;
    HWND btn_ = nullptr;
    int menu_btn_id_ = 0;
    bool enabled_ = true;
    bool focused_ = false;
    ActionSpec action_{};
};

}  // namespace altulanzi
