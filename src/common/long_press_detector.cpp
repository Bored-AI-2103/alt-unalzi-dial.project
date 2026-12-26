/*
================================================================================
 NOME DO ARQUIVO : long_press_detector.cpp
 DESCRIÇÃO       : Implementação da máquina de estados de toque curto/longo
                   e giro do Ulanzi Dial, espelhando o comportamento de
                   ulanzi_dial.py.
 SAÍDA DE DADOS  : Eventos TriggeredAction no disparo imediato ou por timeout.
 SAÍDA DE ERROS  : Estados desconhecidos ou liberações órfãs são descartados.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial da máquina de estados determinística.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#include "long_press_detector.h"

#include <algorithm>

namespace altulanzi {

LongPressDetector::LongPressDetector(uint32_t long_press_ms)
    : long_press_ms_(long_press_ms) {}

void LongPressDetector::set_long_press_ms(uint32_t long_press_ms) {
    long_press_ms_ = long_press_ms;
}

std::optional<TriggeredAction> LongPressDetector::on_event(
    uint8_t func_id,
    uint8_t state,
    bool is_rotation,
    bool has_long_action,
    uint64_t now_ms) {
    if (is_rotation) {
        if (state == 0x01) {
            return TriggeredAction{func_id, false};
        }
        return std::nullopt;
    }

    if (state == 0x01) {
        auto& st = states_[func_id];
        st.pressed = true;
        st.long_fired = false;
        st.has_long_action = has_long_action;
        st.down_time_ms = now_ms;
        return std::nullopt;
    }

    if (state == 0x00) {
        auto it = states_.find(func_id);
        if (it == states_.end() || !it->second.pressed) {
            return std::nullopt;
        }
        it->second.pressed = false;
        if (it->second.long_fired) {
            return std::nullopt;
        }
        return TriggeredAction{func_id, false};
    }

    return std::nullopt;
}

std::vector<TriggeredAction> LongPressDetector::poll_expired(uint64_t now_ms) {
    std::vector<TriggeredAction> fired;
    for (auto& [func_id, st] : states_) {
        if (st.pressed && st.has_long_action && !st.long_fired) {
            if (now_ms >= st.down_time_ms + long_press_ms_) {
                st.long_fired = true;
                fired.push_back(TriggeredAction{func_id, true});
            }
        }
    }
    return fired;
}

std::optional<uint64_t> LongPressDetector::next_deadline_ms() const {
    std::optional<uint64_t> soonest;
    for (const auto& [func_id, st] : states_) {
        (void)func_id;
        if (st.pressed && st.has_long_action && !st.long_fired) {
            const uint64_t deadline = st.down_time_ms + long_press_ms_;
            if (!soonest.has_value() || deadline < *soonest) {
                soonest = deadline;
            }
        }
    }
    return soonest;
}

void LongPressDetector::reset() {
    states_.clear();
}

}  // namespace altulanzi
