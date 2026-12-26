/*
================================================================================
 NOME DO ARQUIVO : about_window.h
 DESCRIÇÃO       : Janela Win32 "About" do AltUlanziDial seguindo o padrão
                   visual definido em visual-identity/about.jpeg (card com
                   ícone, nome, autor, versão/compilação, histórico de
                   atualizações e botão OK, com suporte a WM_DPICHANGED).
 SAÍDA DE DADOS  : Interface informativa modal/não-bloqueante para o usuário.
 SAÍDA DE ERROS  : Tratamento seguro de handles GDI/HICON.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial da AboutWindow seguindo visual-identity/about.jpeg.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#pragma once

#include <windows.h>

namespace altulanzi {

class AboutWindow {
public:
    AboutWindow() = default;
    ~AboutWindow();

    AboutWindow(const AboutWindow&) = delete;
    AboutWindow& operator=(const AboutWindow&) = delete;

    // Abre a janela About (ou traz para frente se já estiver aberta).
    void show(HINSTANCE instance);

    // Fecha e destrói a janela About.
    void close();

    bool is_open() const { return hwnd_ != nullptr; }
    HWND handle() const { return hwnd_; }

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handle_message(UINT msg, WPARAM wp, LPARAM lp);

    void create_controls();
    void recreate_resources();
    void relayout_controls();
    void paint_window(HDC hdc);
    int sx(int px) const;

    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    UINT dpi_ = 96;

    HFONT title_font_ = nullptr;
    HFONT subtitle_font_ = nullptr;
    HFONT version_font_ = nullptr;
    HFONT section_font_ = nullptr;
    HFONT mono_font_ = nullptr;
    HFONT btn_font_ = nullptr;
    HICON app_icon_ = nullptr;
    HBRUSH card_brush_ = nullptr;
    HBRUSH edit_brush_ = nullptr;

    HWND history_edit_ = nullptr;
    HWND ok_btn_ = nullptr;
};

}  // namespace altulanzi
