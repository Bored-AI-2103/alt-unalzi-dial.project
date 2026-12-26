/*
================================================================================
 NOME DO ARQUIVO : tea_protocol.cpp
 DESCRIÇÃO       : Implementação da criptografia TEA e parsing de pacotes BLE
                   do Ulanzi D100H (Dial), compatível byte a byte com
                   ulanzi_dial.py.
 SAÍDA DE DADOS  : Frames TEA cifrados/decifrados e eventos DialEvent.
 SAÍDA DE ERROS  : std::nullopt para frames menores que 16 bytes ou sem 0x8B.
 VERSÃO ATUAL    : 1.0
--------------------------------------------------------------------------------
 HISTÓRICO DE VERSÕES (CHANGELOG):
 [v1.0] - Versão inicial com implementação TEA little-endian e parser 0x8B.
          Linhas afetadas: Estrutura base inicial.
================================================================================
*/

#include "tea_protocol.h"

#include <algorithm>

namespace altulanzi {

namespace {

constexpr uint32_t read_u32_le(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

constexpr void write_u32_le(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

constexpr std::array<uint32_t, 4> kTeaKeyWords = {
    read_u32_le(kTeaKeyBytes.data() + 0),
    read_u32_le(kTeaKeyBytes.data() + 4),
    read_u32_le(kTeaKeyBytes.data() + 8),
    read_u32_le(kTeaKeyBytes.data() + 12),
};

}  // namespace

void tea_encrypt_block(uint32_t& v0, uint32_t& v1) {
    uint32_t total = 0;
    for (int i = 0; i < kTeaRounds; ++i) {
        total += kTeaDelta;
        v0 += (((v1 << 4) + kTeaKeyWords[0]) ^ (v1 + total) ^ ((v1 >> 5) + kTeaKeyWords[1]));
        v1 += (((v0 << 4) + kTeaKeyWords[2]) ^ (v0 + total) ^ ((v0 >> 5) + kTeaKeyWords[3]));
    }
}

void tea_decrypt_block(uint32_t& v0, uint32_t& v1) {
    uint32_t total = kTeaDelta * static_cast<uint32_t>(kTeaRounds);
    for (int i = 0; i < kTeaRounds; ++i) {
        v1 -= (((v0 << 4) + kTeaKeyWords[2]) ^ (v0 + total) ^ ((v0 >> 5) + kTeaKeyWords[3]));
        v0 -= (((v1 << 4) + kTeaKeyWords[0]) ^ (v1 + total) ^ ((v1 >> 5) + kTeaKeyWords[1]));
        total -= kTeaDelta;
    }
}

std::array<uint8_t, 20> encrypt_frame(std::span<const uint8_t> plaintext) {
    std::array<uint8_t, 16> padded{};
    const size_t copy_len = std::min(plaintext.size(), padded.size());
    std::copy_n(plaintext.data(), copy_len, padded.data());

    uint32_t v0 = read_u32_le(padded.data() + 0);
    uint32_t v1 = read_u32_le(padded.data() + 4);
    uint32_t v2 = read_u32_le(padded.data() + 8);
    uint32_t v3 = read_u32_le(padded.data() + 12);

    tea_encrypt_block(v0, v1);
    tea_encrypt_block(v2, v3);

    std::array<uint8_t, 20> frame{};
    write_u32_le(frame.data() + 0, v0);
    write_u32_le(frame.data() + 4, v1);
    write_u32_le(frame.data() + 8, v2);
    write_u32_le(frame.data() + 12, v3);
    // Últimos 4 bytes permanecem 0x00 conforme protocolo observado
    return frame;
}

std::optional<std::array<uint8_t, 16>> decrypt_frame(std::span<const uint8_t> frame) {
    if (frame.size() < 16) {
        return std::nullopt;
    }

    uint32_t e0 = read_u32_le(frame.data() + 0);
    uint32_t e1 = read_u32_le(frame.data() + 4);
    uint32_t e2 = read_u32_le(frame.data() + 8);
    uint32_t e3 = read_u32_le(frame.data() + 12);

    tea_decrypt_block(e0, e1);
    tea_decrypt_block(e2, e3);

    std::array<uint8_t, 16> plaintext{};
    write_u32_le(plaintext.data() + 0, e0);
    write_u32_le(plaintext.data() + 4, e1);
    write_u32_le(plaintext.data() + 8, e2);
    write_u32_le(plaintext.data() + 12, e3);
    return plaintext;
}

std::array<uint8_t, 20> build_heartbeat_frame() {
    return encrypt_frame(kHeartbeatPlain);
}

std::optional<DialEvent> parse_dial_event(std::span<const uint8_t> plaintext) {
    if (plaintext.size() < 4 || plaintext[0] != kEventPacketHeader) {
        return std::nullopt;
    }
    return DialEvent{plaintext[2], plaintext[3]};
}

}  // namespace altulanzi
