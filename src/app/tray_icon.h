/*
================================================================================
 NOME DO ARQUIVO : tray_icon.h
 DESCRIÇÃO       : Gerenciamento do ícone na bandeja do sistema (system tray),
                   tooltip de status, menu de contexto (Configurar / Sair) e
                   recriação após reinício do explorer.exe.
 SAÍDA DE DADOS  : Ícone na área de notificação do Windows e comandos de menu.
 SAÍDA DE ERROS  : Retorno booleano indicando sucesso do Shell_NotifyIconW.
 VERSÃO ATUAL    : 1.1
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial do ícone de traybar com menu Configurar e Sair.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionado identificador kCmdTrayAbout (1003) para opção About
          no menu da traybar (Wave 8).
          Linhas afetadas: 24-28.
================================================================================
*/

#pragma once

#include <windows.h>

#include <string>

namespace altulanzi {

constexpr UINT kWmTrayCallback = WM_APP + 10;
constexpr UINT kCmdTrayConfigure = 1001;
constexpr UINT kCmdTrayExit = 1002;
constexpr UINT kCmdTrayAbout = 1003;

class TrayIcon {
public:
    TrayIcon() = default;
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    // Cria e exibe o ícone na traybar vinculado à janela hwnd.
    bool create(HWND hwnd, HINSTANCE instance, const std::wstring& tooltip);

    // Recria o ícone (ex.: ao receber mensagem TaskbarCreated).
    bool recreate();

    // Atualiza o texto de tooltip (truncado com segurança ao limite do Win32).
    void set_tooltip(const std::wstring& tooltip);

    // Remove o ícone da traybar e libera o handle HICON.
    void destroy();

    // Exibe o menu de contexto com status, Configurar e Sair na posição do cursor.
    void show_context_menu(const std::wstring& status_text) const;

private:
    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    HICON icon_ = nullptr;
    std::wstring tooltip_;
    bool added_ = false;
};

}  // namespace altulanzi
