/*
================================================================================
 NOME DO ARQUIVO : main.cpp
 DESCRIÇÃO       : Ponto de entrada Win32 (wWinMain) do AltUlanziDial. Coordena
                   instância única, traybar, janela de configuração, cliente BLE
                   em background, LongPressDetector e execução de ações Windows.
 SAÍDA DE DADOS  : Aplicação residente na bandeja do sistema (traybar).
 SAÍDA DE ERROS  : Código de saída diferente de 0 em erro fatal de inicialização.
 VERSÃO ATUAL    : 1.6
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial do host principal Win32 do AltUlanziDial.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Alterada a ativação do menu na traybar para clique com botão esquerdo
          do mouse (WM_LBUTTONUP) conforme Wave 2.
          Linhas afetadas: 184-190.
 [v1.2] - Refinada detecção do clique esquerdo na traybar para usar LOWORD(lp)
          suportando WM_LBUTTONUP e NIN_SELECT (Wave 4).
          Linhas afetadas: 186-190.
 [v1.3] - Adicionada abertura do menu na traybar também ao clicar com o botão
          direito (WM_RBUTTONUP / WM_CONTEXTMENU), mantendo botão esquerdo
          (Wave 5).
          Linhas afetadas: 188-196.
 [v1.4] - Removida ação do clique esquerdo na traybar: menu abre somente com
          botão direito (WM_RBUTTONUP / WM_CONTEXTMENU) conforme Wave 6.
          Linhas afetadas: 192-198.
 [v1.5] - Adicionada janela AboutWindow acionada pela opção About do menu da
          traybar (Wave 8).
          Linhas afetadas: 21-26, 94-102, 200-206, 286-290.
 [v1.6] - Padronizado kAppDisplayName ("Alt-UlanziDial") em tooltips e alertas.
          Linhas afetadas: 83, 165, 256.
================================================================================
*/

#include "about_window.h"
#include "action_executor.h"
#include "action_model.h"
#include "app_constants.h"
#include "ble_client.h"
#include "config_window.h"
#include "long_press_detector.h"
#include "tea_protocol.h"
#include "tray_icon.h"
#include "win_utils.h"

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <memory>

namespace altulanzi {

namespace {

constexpr UINT kWmBleEvent = WM_APP + 20;
constexpr UINT kWmBleStatus = WM_APP + 21;
constexpr UINT_PTR kTimerLongPress = 1;

class AppController {
public:
    explicit AppController(HINSTANCE instance) : instance_(instance) {}

    int run() {
        config_path_ = get_config_file_path();
        config_ = load_config_file(config_path_);
        detector_.set_long_press_ms(config_.long_press_ms);

        wm_taskbar_created_ = RegisterWindowMessageW(L"TaskbarCreated");
        wm_shutdown_ = RegisterWindowMessageW(kShutdownMessageName);
        wm_show_config_ = RegisterWindowMessageW(kShowConfigMessageName);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &AppController::wnd_proc;
        wc.hInstance = instance_;
        wc.lpszClassName = kHiddenWindowClassName;
        if (!RegisterClassExW(&wc)) {
            return 1;
        }

        hwnd_ = CreateWindowExW(
            0, kHiddenWindowClassName, kAppName, 0,
            0, 0, 0, 0, nullptr, nullptr, instance_, this);
        if (!hwnd_) {
            return 1;
        }

        tray_.create(hwnd_, instance_, std::wstring(kAppDisplayName) + L" — Iniciando...");

        ble_.set_manual_mac_address(config_.manual_mac_address);
        ble_.set_event_callback([this](DialEvent ev) {
            const WPARAM packed =
                (static_cast<WPARAM>(ev.func_id) << 8) | static_cast<WPARAM>(ev.state);
            PostMessageW(hwnd_, kWmBleEvent, packed, 0);
        });
        ble_.set_status_callback([this](const BleStatusInfo& info) {
            auto* copy = new BleStatusInfo(info);
            if (!PostMessageW(hwnd_, kWmBleStatus, 0, reinterpret_cast<LPARAM>(copy))) {
                delete copy;
            }
        });
        ble_.start();

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (config_win_.is_open() && IsDialogMessageW(config_win_.handle(), &msg)) {
                continue;
            }
            if (about_win_.is_open() && IsDialogMessageW(about_win_.handle(), &msg)) {
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        ble_.stop();
        about_win_.close();
        config_win_.close();
        tray_.destroy();
        return static_cast<int>(msg.wParam);
    }

private:
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        AppController* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = reinterpret_cast<AppController*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd_ = hwnd;
        } else {
            self = reinterpret_cast<AppController*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (self) {
            return self->handle_message(msg, wp, lp);
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void reschedule_long_press_timer(uint64_t now_ms) {
        KillTimer(hwnd_, kTimerLongPress);
        const auto deadline = detector_.next_deadline_ms();
        if (deadline.has_value()) {
            const uint64_t remaining = (*deadline > now_ms) ? (*deadline - now_ms) : 1;
            const UINT delay = static_cast<UINT>(std::min<uint64_t>(remaining, 60000));
            SetTimer(hwnd_, kTimerLongPress, delay, nullptr);
        }
    }

    void dispatch_triggered(const TriggeredAction& trig) {
        const int idx = find_button_index(trig.func_id);
        if (idx < 0) return;

        const auto& btn = config_.buttons[static_cast<size_t>(idx)];
        const ActionSpec& act = trig.is_long ? btn.long_action : btn.short_action;
        if (!act.is_empty()) {
            execute_action(act);
        }
    }

    void open_config_window() {
        config_win_.show(
            instance_,
            config_,
            is_autostart_enabled(),
            ble_.status(),
            [this](const AppConfig& updated, bool autostart) {
                const bool mac_changed =
                    (updated.manual_mac_address != config_.manual_mac_address);
                config_ = updated;
                detector_.set_long_press_ms(config_.long_press_ms);
                detector_.reset();
                KillTimer(hwnd_, kTimerLongPress);

                if (!save_config_file(config_path_, config_)) {
                    MessageBoxW(
                        hwnd_, L"Não foi possível salvar o arquivo de configuração.",
                        kAppDisplayName, MB_ICONERROR | MB_OK);
                }

                set_autostart_enabled(autostart, get_current_exe_path());
                if (mac_changed) {
                    ble_.set_manual_mac_address(config_.manual_mac_address);
                }
            },
            [this]() { ble_.request_reconnect(); });
    }

    LRESULT handle_message(UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == wm_taskbar_created_ && wm_taskbar_created_ != 0) {
            tray_.recreate();
            return 0;
        }
        if (msg == wm_shutdown_ && wm_shutdown_ != 0) {
            DestroyWindow(hwnd_);
            return 0;
        }
        if (msg == wm_show_config_ && wm_show_config_ != 0) {
            open_config_window();
            return 0;
        }

        switch (msg) {
            case kWmTrayCallback: {
                const UINT notify_ev = LOWORD(lp);
                if (notify_ev == WM_RBUTTONUP || notify_ev == WM_CONTEXTMENU) {
                    tray_.show_context_menu(ble_.status().message);
                }
                return 0;
            }

            case WM_COMMAND:
                if (LOWORD(wp) == kCmdTrayConfigure) {
                    open_config_window();
                    return 0;
                }
                if (LOWORD(wp) == kCmdTrayAbout) {
                    about_win_.show(instance_);
                    return 0;
                }
                if (LOWORD(wp) == kCmdTrayExit) {
                    DestroyWindow(hwnd_);
                    return 0;
                }
                break;

            case kWmBleEvent: {
                const uint8_t func_id = static_cast<uint8_t>((wp >> 8) & 0xFFu);
                const uint8_t state = static_cast<uint8_t>(wp & 0xFFu);
                const int idx = find_button_index(func_id);
                if (idx >= 0) {
                    const auto& btn = config_.buttons[static_cast<size_t>(idx)];
                    const bool has_long = btn.supports_long_press && !btn.long_action.is_empty();
                    const uint64_t now = monotonic_ms();
                    const auto trig =
                        detector_.on_event(func_id, state, btn.is_rotation, has_long, now);
                    if (trig.has_value()) {
                        dispatch_triggered(*trig);
                    }
                    reschedule_long_press_timer(now);
                }
                return 0;
            }

            case WM_TIMER:
                if (wp == kTimerLongPress) {
                    const uint64_t now = monotonic_ms();
                    const auto expired = detector_.poll_expired(now);
                    for (const auto& trig : expired) {
                        dispatch_triggered(trig);
                    }
                    reschedule_long_press_timer(now);
                    return 0;
                }
                break;

            case kWmBleStatus: {
                std::unique_ptr<BleStatusInfo> info(reinterpret_cast<BleStatusInfo*>(lp));
                if (info) {
                    tray_.set_tooltip(std::wstring(kAppDisplayName) + L" — " + info->message);
                    if (info->state != BleConnectionState::Connected) {
                        detector_.reset();
                        KillTimer(hwnd_, kTimerLongPress);
                    }
                    if (config_win_.is_open()) {
                        config_win_.update_ble_status(*info);
                    }
                }
                return 0;
            }

            case WM_DESTROY:
                KillTimer(hwnd_, kTimerLongPress);
                PostQuitMessage(0);
                return 0;

            default:
                break;
        }
        return DefWindowProcW(hwnd_, msg, wp, lp);
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT wm_taskbar_created_ = 0;
    UINT wm_shutdown_ = 0;
    UINT wm_show_config_ = 0;

    std::filesystem::path config_path_;
    AppConfig config_{};
    LongPressDetector detector_{kDefaultLongPressMs};
    TrayIcon tray_;
    ConfigWindow config_win_;
    AboutWindow about_win_;
    BleDialClient ble_;
};

}  // namespace

}  // namespace altulanzi

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    INITCOMMONCONTROLSEX icc{};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&icc);

    HANDLE mutex = CreateMutexW(nullptr, FALSE, altulanzi::kSingleInstanceMutexName);
    if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        altulanzi::notify_running_app_show_config();
        CloseHandle(mutex);
        return 0;
    }

    altulanzi::AppController app(instance);
    const int code = app.run();

    if (mutex) {
        CloseHandle(mutex);
    }
    return code;
}
