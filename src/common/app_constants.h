/*
================================================================================
 NOME DO ARQUIVO : app_constants.h
 DESCRIÇÃO       : Constantes globais compartilhadas entre o aplicativo,
                   instalador, desinstalador e testes (nomes, versão, GUIDs,
                   IDs de recursos, chaves de Registro e IPC).
 SAÍDA DE DADOS  : Constantes em tempo de compilação no namespace altulanzi.
 SAÍDA DE ERROS  : Não aplicável (header somente de constantes).
 VERSÃO ATUAL    : 1.6
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com constantes de identidade, Registro, IPC e BLE.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionada constante kResIdTrayIcon (102) para ícone dedicado da
          traybar proveniente de visual-identity/.
          Linhas afetadas: 41-46.
 [v1.2] - Atualizada kAppVersion para 1.0.4 (Wave 3).
          Linhas afetadas: 22-24.
 [v1.3] - Atualizada kAppVersion para 1.0.8 (Wave 7).
          Linhas afetadas: 22-24.
 [v1.4] - Atualizada kAppVersion para 1.0.9 (Wave 8).
          Linhas afetadas: 24-26.
 [v1.5] - Atualizada kAppVersion para 1.0.10 (Wave 9).
          Linhas afetadas: 26-28.
 [v1.6] - Padronizados kAppDisplayName ("Alt-UlanziDial"), kAppPublisher /
          kAppAuthor ("Bored-AI-2103"), kAppGitUrl e kAppVersion ("1.0.11").
          Linhas afetadas: 33-45.
================================================================================
*/

#pragma once

#include <cstdint>

namespace altulanzi {

// Identificador interno estável (pastas, chaves de Registro e Mutex - mantém retrocompatibilidade)
constexpr wchar_t kAppName[] = L"AltUlanziDial";
// Nome oficial de exibição padronizado na interface e metadados
constexpr wchar_t kAppDisplayName[] = L"Alt-UlanziDial";
constexpr wchar_t kAppVersion[] = L"1.0.11";
constexpr wchar_t kAppAuthor[] = L"Bored-AI-2103";
constexpr wchar_t kAppAuthorByline[] = L"by Bored-AI-2103";
constexpr wchar_t kAppPublisher[] = L"Bored-AI-2103";
constexpr wchar_t kAppGitUrl[] = L"https://github.com/Bored-AI-2103";
constexpr wchar_t kAppExeName[] = L"AltUlanziDial.exe";
constexpr wchar_t kUninstallExeName[] = L"uninstall.exe";
constexpr wchar_t kConfigFileName[] = L"config.ini";

// Sincronização de instância única e IPC para encerramento limpo / abrir config
constexpr wchar_t kSingleInstanceMutexName[] = L"Local\\AltUlanziDial_SingleInstance_Mutex";
constexpr wchar_t kHiddenWindowClassName[] = L"AltUlanziDial_HiddenTrayHost";
constexpr wchar_t kShutdownMessageName[] = L"AltUlanziDial_WM_Shutdown";
constexpr wchar_t kShowConfigMessageName[] = L"AltUlanziDial_WM_ShowConfig";

// Registro do Windows (escopo HKCU - por usuário, sem UAC)
constexpr wchar_t kRunRegPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kUninstallRegPath[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\AltUlanziDial";

// IDs de recursos embutidos
constexpr int kResIdAppIcon = 101;
constexpr int kResIdTrayIcon = 102;
constexpr int kResIdPayloadAppExe = 201;
constexpr int kResIdPayloadUninstallExe = 202;

// Protocolo BLE Ulanzi D100H (espelhando ulanzi_dial.py)
constexpr uint32_t kDefaultLongPressMs = 600;
constexpr uint32_t kMinLongPressMs = 200;
constexpr uint32_t kMaxLongPressMs = 3000;
constexpr uint32_t kHeartbeatIntervalMs = 1000;

}  // namespace altulanzi
