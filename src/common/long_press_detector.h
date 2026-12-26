/*
================================================================================
 NOME DO ARQUIVO : long_press_detector.h
 DESCRIÇÃO       : Máquina de estados determinística para detecção de toque
                   curto, toque longo e giro imediato do Ulanzi Dial.
 SAÍDA DE DADOS  : Eventos TriggeredAction (func_id + flag is_long).
 SAÍDA DE ERROS  : Eventos duplicados ou 'up' sem 'down' são ignorados com
                   segurança.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial desacoplada de I/O e relógio para testes unitários.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#pragma once

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace altulanzi {

struct TriggeredAction {
    uint8_t func_id = 0;
    bool is_long = false;
};

class LongPressDetector {
public:
    explicit LongPressDetector(uint32_t long_press_ms = 600);

    // Atualiza o limiar de toque longo em milissegundos.
    void set_long_press_ms(uint32_t long_press_ms);

    // Processa um evento bruto (func_id, state) no instante now_ms.
    // Retorna ação imediata quando aplicável (giro ou short-press no up).
    std::optional<TriggeredAction> on_event(
        uint8_t func_id,
        uint8_t state,
        bool is_rotation,
        bool has_long_action,
        uint64_t now_ms);

    // Verifica botões pressionados cujo temporizador de toque longo expirou em now_ms.
    std::vector<TriggeredAction> poll_expired(uint64_t now_ms);

    // Retorna o próximo timestamp (ms) de vencimento de toque longo, se houver.
    std::optional<uint64_t> next_deadline_ms() const;

    // Reseta o estado de todos os botões (ex.: ao desconectar do Dial).
    void reset();

private:
    struct ButtonState {
        bool pressed = false;
        bool long_fired = false;
        bool has_long_action = false;
        uint64_t down_time_ms = 0;
    };

    uint32_t long_press_ms_;
    std::unordered_map<uint8_t, ButtonState> states_;
};

}  // namespace altulanzi
