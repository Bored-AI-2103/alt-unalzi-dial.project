/*
================================================================================
 NOME DO ARQUIVO : test_core.cpp
 DESCRIÇÃO       : Suíte de testes unitários para os módulos compartilhados:
                   criptografia TEA (paridade byte a byte com ulanzi_dial.py),
                   parser de pacotes 0x8B, LongPressDetector e ActionModel/INI.
 SAÍDA DE DADOS  : Relatório de testes no stdout; código de saída 0 se todos
                   passarem.
 SAÍDA DE ERROS  : Mensagens de falha no stderr e código de saída 1.
 VERSÃO ATUAL    : 1.2
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial cobrindo TEA, protocolo 0x8B, LongPressDetector e INI.
          Linhas afetadas: Estrutura base inicial.
 [v1.1] - Adicionado teste unitário para has_existing_installation_at (Wave 3).
          Linhas afetadas: 155-182.
 [v1.2] - Adicionados testes unitários para constantes padronizadas
          (Alt-UlanziDial / Bored-AI-2103) e cálculo de dimensões por DPI.
          Linhas afetadas: 192-218.
================================================================================
*/

#include "action_model.h"
#include "app_constants.h"
#include "long_press_detector.h"
#include "tea_protocol.h"
#include "win_utils.h"

#include <windows.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] linha " << line << ": " << expr << "\n";
        ++g_failures;
    }
}

#define EXPECT(expr) check((expr), #expr, __LINE__)

void test_tea_parity_with_python() {
    using namespace altulanzi;

    // Vetor ouro gerado diretamente pelo algoritmo de ulanzi_dial.py
    const std::array<uint8_t, 20> expected_hb = {
        0x24, 0x56, 0x9E, 0xF2, 0x28, 0xE1, 0x45, 0xA1,
        0x38, 0x90, 0xC4, 0x99, 0xA3, 0x60, 0xAA, 0xAD,
        0x00, 0x00, 0x00, 0x00};

    const auto actual_hb = build_heartbeat_frame();
    EXPECT(actual_hb == expected_hb);

    const auto dec_hb = decrypt_frame(actual_hb);
    EXPECT(dec_hb.has_value());
    if (dec_hb.has_value()) {
        EXPECT((*dec_hb)[0] == 0x06);
        EXPECT((*dec_hb)[1] == 0x01);
        EXPECT((*dec_hb)[2] == 0x23);
        EXPECT((*dec_hb)[3] == 0x00);
        EXPECT((*dec_hb)[4] == 0x01);
        for (size_t i = 5; i < 16; ++i) {
            EXPECT((*dec_hb)[i] == 0x00);
        }
    }

    // Vetor ouro para evento de botão 0x02 down (0x8B 0x00 0x02 0x01)
    const std::array<uint8_t, 20> expected_ev = {
        0x90, 0x5A, 0x5A, 0x29, 0x81, 0xDC, 0x20, 0x98,
        0x38, 0x90, 0xC4, 0x99, 0xA3, 0x60, 0xAA, 0xAD,
        0x00, 0x00, 0x00, 0x00};

    const auto dec_ev = decrypt_frame(expected_ev);
    EXPECT(dec_ev.has_value());
    if (dec_ev.has_value()) {
        const auto ev = parse_dial_event(*dec_ev);
        EXPECT(ev.has_value());
        EXPECT(ev->func_id == 0x02);
        EXPECT(ev->state == 0x01);
    }

    // Frame curto (<16 bytes) deve falhar graciosamente
    const std::array<uint8_t, 8> short_frame{};
    EXPECT(!decrypt_frame(short_frame).has_value());

    // Pacote sem prefixo 0x8B deve ser ignorado
    const std::array<uint8_t, 4> non_event = {0x06, 0x01, 0x02, 0x01};
    EXPECT(!parse_dial_event(non_event).has_value());
}

void test_long_press_detector() {
    using namespace altulanzi;

    LongPressDetector det(600);

    // 1) Rotação dispara imediatamente no state 0x01 e ignora state 0x00
    auto r1 = det.on_event(0x0A, 0x01, true, false, 100);
    EXPECT(r1.has_value() && r1->func_id == 0x0A && !r1->is_long);
    auto r2 = det.on_event(0x0A, 0x00, true, false, 120);
    EXPECT(!r2.has_value());

    // 2) Botão sem ação longa: mesmo segurando por 2000ms dispara short no up
    EXPECT(!det.on_event(0x01, 0x01, false, false, 1000).has_value());
    EXPECT(!det.next_deadline_ms().has_value());
    EXPECT(det.poll_expired(3000).empty());
    auto s1 = det.on_event(0x01, 0x00, false, false, 3000);
    EXPECT(s1.has_value() && s1->func_id == 0x01 && !s1->is_long);

    // 3) Botão com ação longa solto antes de 600ms -> short-press
    EXPECT(!det.on_event(0x02, 0x01, false, true, 4000).has_value());
    EXPECT(det.next_deadline_ms().has_value() && *det.next_deadline_ms() == 4600);
    EXPECT(det.poll_expired(4599).empty());
    auto s2 = det.on_event(0x02, 0x00, false, true, 4599);
    EXPECT(s2.has_value() && s2->func_id == 0x02 && !s2->is_long);

    // 4) Botão com ação longa segurado >= 600ms -> dispara long no poll e suprime short no up
    EXPECT(!det.on_event(0x02, 0x01, false, true, 5000).has_value());
    auto fired = det.poll_expired(5600);
    EXPECT(fired.size() == 1 && fired[0].func_id == 0x02 && fired[0].is_long);
    EXPECT(det.poll_expired(6000).empty());
    EXPECT(!det.on_event(0x02, 0x00, false, true, 6100).has_value());

    // 5) Up sem down prévio é ignorado
    EXPECT(!det.on_event(0x04, 0x00, false, false, 7000).has_value());

    // 6) Reset limpa estados pendentes
    EXPECT(!det.on_event(0x03, 0x01, false, true, 8000).has_value());
    det.reset();
    EXPECT(!det.next_deadline_ms().has_value());
    EXPECT(det.poll_expired(9000).empty());
}

void test_action_model_and_ini_roundtrip() {
    using namespace altulanzi;

    AppConfig cfg = make_default_config();
    EXPECT(cfg.long_press_ms == 600);
    EXPECT(cfg.buttons.size() == 10);
    EXPECT(cfg.buttons[1].func_id == 0x02);
    EXPECT(cfg.buttons[1].short_action.kind == ActionKind::MediaPlayPause);
    EXPECT(cfg.buttons[1].long_action.kind == ActionKind::SystemLockScreen);
    EXPECT(!cfg.buttons[6].supports_long_press);  // 0x07 clique do dial
    EXPECT(cfg.buttons[8].is_rotation);           // 0x09 giro anti-horário

    // Personaliza rótulo, atalho, mídia e tempo de toque longo
    cfg.long_press_ms = 850;
    cfg.manual_mac_address = L"AA:BB:CC:DD:EE:FF";
    cfg.buttons[0].label = L"Ação Personalizada ÇÃÕ";
    cfg.buttons[0].short_action = ActionSpec{ActionKind::Hotkey, kModCtrl | kModShift, 'M'};
    cfg.buttons[0].long_action = ActionSpec{ActionKind::MediaStop, 0, 0};

    const std::wstring disp = format_action_display(cfg.buttons[0].short_action);
    EXPECT(disp == L"Ctrl+Shift+M");

    const std::string ini = serialize_config_ini(cfg);
    const AppConfig parsed = deserialize_config_ini(ini);

    EXPECT(parsed.long_press_ms == 850);
    EXPECT(parsed.manual_mac_address == L"AA:BB:CC:DD:EE:FF");
    EXPECT(parsed.buttons[0].label == L"Ação Personalizada ÇÃÕ");
    EXPECT(parsed.buttons[0].short_action == cfg.buttons[0].short_action);
    EXPECT(parsed.buttons[0].long_action == cfg.buttons[0].long_action);
    EXPECT(parsed.buttons[1].long_action.kind == ActionKind::SystemLockScreen);

    // Valores fora da faixa são limitados com segurança
    const AppConfig clamped = deserialize_config_ini("[General]\nlong_press_ms=10\n");
    EXPECT(clamped.long_press_ms == 200);
}

void test_existing_installation_detection() {
    using namespace altulanzi;

    const auto tmp =
        std::filesystem::temp_directory_path() / L"AltUlanziDial_UnitTest_InstallDetect";
    std::error_code ec;
    std::filesystem::remove_all(tmp, ec);
    std::filesystem::create_directories(tmp, ec);

    EXPECT(!has_existing_installation_at(tmp));
    EXPECT(!has_existing_installation_at({}));

    {
        std::ofstream ofs(tmp / kAppExeName, std::ios::binary);
        ofs << "stub";
    }
    EXPECT(has_existing_installation_at(tmp));

    std::filesystem::remove_all(tmp, ec);
}

void test_identity_and_dpi_helpers() {
    using namespace altulanzi;

    EXPECT(std::wstring(kAppDisplayName) == L"Alt-UlanziDial");
    EXPECT(std::wstring(kAppPublisher) == L"Bored-AI-2103");
    EXPECT(std::wstring(kAppAuthorByline) == L"by Bored-AI-2103");

    const unsigned int sys_dpi = get_dpi_for_window_or_system(nullptr);
    EXPECT(sys_dpi >= 96 && sys_dpi <= 480);

    int w96 = 0, h96 = 0;
    int w144 = 0, h144 = 0;
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    compute_window_size_for_dpi(640, 480, style, 0, 96, w96, h96);
    compute_window_size_for_dpi(640, 480, style, 0, 144, w144, h144);
    EXPECT(w96 > 640 && h96 > 480);
    EXPECT(w144 > w96 && h144 > h96);
}

}  // namespace

int main() {
    test_tea_parity_with_python();
    test_long_press_detector();
    test_action_model_and_ini_roundtrip();
    test_existing_installation_detection();
    test_identity_and_dpi_helpers();

    if (g_failures > 0) {
        std::cerr << "Total de falhas: " << g_failures << "\n";
        return 1;
    }
    std::cout << "Todos os testes unitarios passaram com sucesso!\n";
    return 0;
}
