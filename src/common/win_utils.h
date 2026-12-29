/*
================================================================================
 NOME DO ARQUIVO : win_utils.h
 DESCRIÇÃO       : Utilitários Win32 compartilhados entre aplicativo, instalador
                   e desinstalador (conversão UTF-8/UTF-16, diretórios do
                   usuário, autostart, atalhos .lnk, IPC e registro Uninstall).
 SAÍDA DE DADOS  : Caminhos de sistema, operações no Registro e atalhos Windows.
 SAÍDA DE ERROS  : Retorno booleano indicando sucesso/falha nas APIs Win32.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial dos utilitários Win32 reutilizáveis.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionadas InstalledAppInfo, detect_existing_installation e
          has_existing_installation_at (reutilizadas por install e uninstall).
          Linhas afetadas: 21-26, 61-70.
 [v1.2] - Adicionados utilitários compartilhados de DPI multi-monitor
          (get_dpi_for_window_or_system e compute_window_size_for_dpi).
          Linhas afetadas: 82-95.
================================================================================
*/

#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace altulanzi {

struct InstalledAppInfo {
    std::filesystem::path install_dir;
    std::wstring version;
};

// Converte string UTF-8 para UTF-16 (std::wstring).
std::wstring utf8_to_wide(std::string_view utf8);

// Converte string UTF-16 (std::wstring) para UTF-8.
std::string wide_to_utf8(std::wstring_view wide);

// Retorna %LocalAppData%\AltUlanziDial (pasta padrão de instalação por usuário).
std::filesystem::path get_default_install_dir();

// Retorna %AppData%\AltUlanziDial (pasta padrão de configurações do usuário).
std::filesystem::path get_config_dir();

// Retorna %AppData%\AltUlanziDial\config.ini.
std::filesystem::path get_config_file_path();

// Retorna %AppData%\Microsoft\Windows\Start Menu\Programs\AltUlanziDial.
std::filesystem::path get_start_menu_dir();

// Retorna o caminho completo do executável atual.
std::filesystem::path get_current_exe_path();

// Verifica se o AltUlanziDial está configurado para iniciar com o Windows (HKCU\...\Run).
bool is_autostart_enabled();

// Habilita ou desabilita a inicialização automática com o Windows apontando para exe_path.
bool set_autostart_enabled(bool enabled, const std::filesystem::path& exe_path);

// Cria um atalho .lnk do Windows usando IShellLinkW (requer COM inicializado ou inicializa localmente).
bool create_windows_shortcut(
    const std::filesystem::path& shortcut_path,
    const std::filesystem::path& target_path,
    const std::wstring& description,
    const std::filesystem::path& working_dir);

// Registra o aplicativo em HKCU\Software\Microsoft\Windows\CurrentVersion\Uninstall\AltUlanziDial.
bool register_uninstall_entry(
    const std::filesystem::path& install_dir,
    const std::filesystem::path& app_exe_path,
    const std::filesystem::path& uninstall_exe_path);

// Remove a entrada de Uninstall do Registro.
bool unregister_uninstall_entry();

// Verifica se uma pasta contém uma instalação existente do AltUlanziDial.
bool has_existing_installation_at(const std::filesystem::path& dir);

// Detecta instalação anterior do AltUlanziDial via Registro Uninstall ou pasta padrão.
std::optional<InstalledAppInfo> detect_existing_installation();

// Solicita encerramento limpo de uma instância ativa do AltUlanziDial e aguarda até timeout_ms.
bool stop_running_app_instance(unsigned long timeout_ms = 5000);

// Sinaliza para uma instância ativa abrir a janela de configuração (se existir).
bool notify_running_app_show_config();

// Obtém timestamp monotônico em milissegundos (GetTickCount64).
uint64_t monotonic_ms();

// Obtém o DPI da janela informada (GetDpiForWindow) ou o DPI do sistema caso hwnd seja nulo.
unsigned int get_dpi_for_window_or_system(void* hwnd = nullptr);

// Calcula largura e altura totais da janela para uma área cliente base (96 DPI) usando
// AdjustWindowRectExForDpi no DPI alvo (evitando corte de borda inferior em multi-monitor).
void compute_window_size_for_dpi(
    int client_w_96,
    int client_h_96,
    unsigned long style,
    unsigned long ex_style,
    unsigned int dpi,
    int& out_win_w,
    int& out_win_h);

}  // namespace altulanzi
