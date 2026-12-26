/*
================================================================================
 NOME DO ARQUIVO : tea_protocol.h
 DESCRIÇÃO       : Interface da criptografia TEA e decodificação do protocolo
                   BLE do Ulanzi D100H (Dial), portado de ulanzi_dial.py.
 SAÍDA DE DADOS  : Frames criptografados (20 bytes), blocos decifrados (16 bytes)
                   e estruturas DialEvent.
 SAÍDA DE ERROS  : std::nullopt em frames inválidos ou incompletos.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com TEA (32 rodadas), frames de heartbeat e parser 0x8B.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace altulanzi {

constexpr uint32_t kTeaDelta = 0x9E3779B9u;
constexpr int kTeaRounds = 32;
constexpr uint8_t kEventPacketHeader = 0x8Bu;

// Chave TEA extraída do protocolo Ulanzi D100H (ulanzi_dial.py)
constexpr std::array<uint8_t, 16> kTeaKeyBytes = {
    0xCA, 0xBA, 0xA5, 0xCA, 0x6D, 0x8A, 0x2A, 0xBC,
    0xBA, 0x9E, 0x5A, 0xCA, 0xCA, 0x8B, 0xB8, 0x9B};

// Payload em texto claro do heartbeat periódico (1 s)
constexpr std::array<uint8_t, 5> kHeartbeatPlain = {0x06, 0x01, 0x23, 0x00, 0x01};

struct DialEvent {
    uint8_t func_id = 0;  // 0x01..0x0A
    uint8_t state = 0;    // 0x01 = pressionado/giro, 0x00 = solto
};

// Cifra um bloco de 64 bits (v0, v1) usando TEA de 32 rodadas.
void tea_encrypt_block(uint32_t& v0, uint32_t& v1);

// Decifra um bloco de 64 bits (v0, v1) usando TEA de 32 rodadas.
void tea_decrypt_block(uint32_t& v0, uint32_t& v1);

// Cifra um payload (até 16 bytes, preenchido com 0x00) em um frame de 20 bytes.
std::array<uint8_t, 20> encrypt_frame(std::span<const uint8_t> plaintext);

// Decifra um frame recebido (mínimo 16 bytes) em 16 bytes de texto claro.
std::optional<std::array<uint8_t, 16>> decrypt_frame(std::span<const uint8_t> frame);

// Gera o frame criptografado de 20 bytes pronto para envio de heartbeat.
std::array<uint8_t, 20> build_heartbeat_frame();

// Extrai o evento do Dial (func_id e state) de um payload já decifrado.
std::optional<DialEvent> parse_dial_event(std::span<const uint8_t> plaintext);

// Retorna true se o func_id corresponder a um evento de rotação (0x09 ou 0x0A).
constexpr bool is_rotation_func(uint8_t func_id) {
    return func_id == 0x09 || func_id == 0x0A;
}

// Retorna true se o func_id suportar toque longo (0x01..0x06 e 0x08).
constexpr bool supports_long_press_func(uint8_t func_id) {
    return (func_id >= 0x01 && func_id <= 0x06) || func_id == 0x08;
}

}  // namespace altulanzi
