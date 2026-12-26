#!/usr/bin/env python3
"""
Ulanzi D100H (Dial) sem Ulanzi Studio - v3
Baseado em protocolo obtido por engenharia reversa (TEA + GATT 0x1971)

Requisitos (Windows):
    pip install bleak pynput

Uso:
    1. Pareie o Dial no Bluetooth do Windows.
    2. Feche completamente o Ulanzi Studio.
    3. Rode:
           py ulanzi_dial.py                      (acha o Dial pareado)
           py ulanzi_dial.py XX:XX:XX:XX:XX:XX    (usa o endereço informado)

Mapeamento (ACTION_MAP):
    id: (ação_curta, ação_longa)     # use None quando não houver ação

    Sem ação longa, o toque é sempre tratado como curto, não importa a duração.
    No giro, cada "clique" executa a ação curta na hora.
    Enquanto o script roda, o Dial deixa de executar as funções de fábrica.
"""

import asyncio
import contextlib
import ctypes
import re
import struct
import subprocess
import sys
import time
from typing import Callable, Dict, Optional

from bleak import BleakClient, BleakScanner
from bleak.backends.device import BLEDevice
from bleak.exc import BleakDeviceNotFoundError
from pynput.keyboard import Controller, Key

# ============== Configuração ==============
LONG_PRESS_MS = 600      # tempo para considerar toque longo
LOG_RAW = False          # True mostra todo pacote recebido

# ============== Protocolo ==============
WRITE_UUID  = "0000fd01-0000-1000-8000-00805f9b34fb"
NOTIFY_UUID = "0000fd00-0000-1000-8000-00805f9b34fb"

TEA_KEY = bytes.fromhex("CABAA5CA6D8A2ABCBA9E5ACACA8BB89B")
KEY = struct.unpack("<4I", TEA_KEY)
DELTA = 0x9E3779B9
ROUNDS = 32
MASK = 0xFFFFFFFF

HEARTBEAT_PLAIN = bytes([0x06, 0x01, 0x23, 0x00, 0x01])


def tea_encrypt_block(v0: int, v1: int) -> tuple[int, int]:
    total = 0
    for _ in range(ROUNDS):
        total = (total + DELTA) & MASK
        v0 = (v0 + (((v1 << 4) + KEY[0]) ^ (v1 + total) ^ ((v1 >> 5) + KEY[1]))) & MASK
        v1 = (v1 + (((v0 << 4) + KEY[2]) ^ (v0 + total) ^ ((v0 >> 5) + KEY[3]))) & MASK
    return v0, v1


def tea_decrypt_block(v0: int, v1: int) -> tuple[int, int]:
    total = (DELTA * ROUNDS) & MASK
    for _ in range(ROUNDS):
        v1 = (v1 - (((v0 << 4) + KEY[2]) ^ (v0 + total) ^ ((v0 >> 5) + KEY[3]))) & MASK
        v0 = (v0 - (((v1 << 4) + KEY[0]) ^ (v1 + total) ^ ((v1 >> 5) + KEY[1]))) & MASK
        total = (total - DELTA) & MASK
    return v0, v1


def encrypt_frame(plaintext: bytes) -> bytes:
    v0, v1, v2, v3 = struct.unpack("<4I", plaintext.ljust(16, b"\x00")[:16])
    e0, e1 = tea_encrypt_block(v0, v1)
    e2, e3 = tea_encrypt_block(v2, v3)
    return struct.pack("<4I", e0, e1, e2, e3) + b"\x00" * 4


def decrypt_frame(frame: bytes) -> bytes:
    if len(frame) < 16:
        return b""
    e0, e1, e2, e3 = struct.unpack("<4I", frame[:16])
    v0, v1 = tea_decrypt_block(e0, e1)
    v2, v3 = tea_decrypt_block(e2, e3)
    return struct.pack("<4I", v0, v1, v2, v3)


# ============== Ações ==============
kb = Controller()


def tap(key, label: str):
    print(f"→ {label}")
    kb.press(key)
    kb.release(key)


def action_lock_screen():
    # Win+L simulado é ignorado pelo Windows; usa a API do sistema
    print("→ Bloquear tela")
    ctypes.windll.user32.LockWorkStation()


def action_play_pause():
    tap(Key.media_play_pause, "Play/Pause")


def action_next_track():
    tap(Key.media_next, "Próxima")


def action_prev_track():
    tap(Key.media_previous, "Anterior")


def action_volume_up():
    tap(Key.media_volume_up, "Volume +")


def action_volume_down():
    tap(Key.media_volume_down, "Volume -")


def action_mute():
    tap(Key.media_volume_mute, "Mudo")


def ctrl(letter: str, label: str):
    print(f"→ {label}")
    with kb.pressed(Key.ctrl):
        kb.press(letter)
        kb.release(letter)


def action_copy():
    ctrl("c", "Copiar")


def action_paste():
    ctrl("v", "Colar")


def action_undo():
    ctrl("z", "Desfazer")


def action_redo():
    ctrl("y", "Refazer")


Action = Optional[Callable[[], None]]

# id da tecla -> (ação_curta, ação_longa)
ACTION_MAP: Dict[int, tuple[Action, Action]] = {
    0x01: (action_prev_track, None),           # superior esquerda
    0x02: (action_play_pause, action_lock_screen),  # superior do meio
    0x03: (action_next_track, None),           # superior direita
    0x04: (action_paste, None),                # lateral esquerda de cima
    0x05: (action_redo, None),                 # lateral direita de cima
    0x06: (action_copy, None),                 # lateral esquerda de baixo
    0x07: (action_mute, None),                 # clique do dial (não tem toque longo)
    0x08: (action_undo, None),                 # lateral direita de baixo
    0x09: (action_volume_down, None),          # giro anti-horário
    0x0A: (action_volume_up, None),            # giro horário
}

ROTATION_IDS = {0x09, 0x0A}


# ============== Detector de toque curto/longo ==============
class ButtonState:
    def __init__(self):
        self.pressed = False
        self.down_time = 0.0
        self.long_fired = False
        self.timer_task: Optional[asyncio.Task] = None

    def cancel_timer(self):
        if self.timer_task and not self.timer_task.done():
            self.timer_task.cancel()
        self.timer_task = None


class LongPressDetector:
    def __init__(self, long_ms: int = LONG_PRESS_MS):
        self.long_ms = long_ms
        self.buttons: Dict[int, ButtonState] = {}

    async def _long_timer(self, func: int, action: Callable[[], None]):
        await asyncio.sleep(self.long_ms / 1000)
        st = self.buttons[func]
        if st.pressed:
            st.long_fired = True
            print(f"[long-press] func=0x{func:02x}")
            action()

    def on_down(self, func: int):
        st = self.buttons.setdefault(func, ButtonState())
        st.cancel_timer()
        st.pressed = True
        st.long_fired = False
        st.down_time = time.monotonic()

        long_action = ACTION_MAP.get(func, (None, None))[1]
        if long_action:
            st.timer_task = asyncio.create_task(self._long_timer(func, long_action))
        print(f"[down] func=0x{func:02x}")

    def on_up(self, func: int):
        st = self.buttons.get(func)
        if not st or not st.pressed:
            print(f"[up sem down] func=0x{func:02x}")
            return

        st.pressed = False
        st.cancel_timer()
        elapsed = (time.monotonic() - st.down_time) * 1000
        print(f"[up]   func=0x{func:02x}  ({elapsed:.0f} ms)")

        if st.long_fired:
            return

        print(f"[short-press] func=0x{func:02x}")
        short_action = ACTION_MAP.get(func, (None, None))[0]
        if short_action:
            short_action()
        else:
            print(f"  (sem ação curta para 0x{func:02x})")

    def reset(self):
        for st in self.buttons.values():
            st.cancel_timer()
            st.pressed = False


detector = LongPressDetector()


def handle_event(plaintext: bytes):
    if LOG_RAW:
        print(f"[raw] {plaintext.hex(' ')}")

    if len(plaintext) < 4 or plaintext[0] != 0x8B:
        return

    func, state = plaintext[2], plaintext[3]

    if func in ROTATION_IDS and state == 0x01:
        short_action = ACTION_MAP.get(func, (None, None))[0]
        if short_action:
            short_action()
    elif state == 0x01:
        detector.on_down(func)
    elif state == 0x00:
        detector.on_up(func)
    else:
        print(f"[estado desconhecido] func=0x{func:02x} state=0x{state:02x}")


# ============== BLE ==============
def find_paired_dial() -> Optional[str]:
    """Pergunta ao Windows o endereço do Dial pareado (ele muda ao parear de novo)."""
    command = ("Get-PnpDevice -Class Bluetooth -PresentOnly | "
               "Where-Object FriendlyName -like '*Ulanzi*' | "
               "Select-Object -ExpandProperty InstanceId")
    try:
        output = subprocess.run(["powershell", "-NoProfile", "-Command", command],
                                capture_output=True, text=True, timeout=20).stdout
    except (OSError, subprocess.SubprocessError):
        return None

    match = re.search(r"BTHLE\\DEV_([0-9A-F]{12})", output, re.IGNORECASE)
    if not match:
        return None
    digits = match.group(1).upper()
    address = ":".join(digits[i:i + 2] for i in range(0, 12, 2))
    print(f"Dial pareado: {address}")
    return address


async def find_dial() -> Optional[str]:
    paired = find_paired_dial()
    if paired:
        return paired

    print("Procurando Ulanzi Dial...")
    devices = await BleakScanner.discover(timeout=5.0)

    # Primeiro os nomes específicos; "dial" só como último recurso
    for terms in (("ulanzi", "d100h", "kehwin"), ("dial",)):
        for d in devices:
            name = (d.name or "").lower()
            if any(t in name for t in terms):
                print(f"  encontrado: {d.name}  [{d.address}]")
                return d.address

    print("Dial não encontrado. Dispositivos vistos no scan:")
    for d in devices:
        print(f"  {d.address}  {d.name or '(sem nome)'}")
    return None


@contextlib.asynccontextmanager
async def open_client(address: str, **kwargs):
    """Conecta direto pelo endereço, sem scan.

    Um Dial já pareado e conectado ao Windows não se anuncia, e o bleak não o
    acha se receber só o texto do endereço. Passando um BLEDevice, o scan é pulado.
    Tenta os tipos de endereço até o Windows reconhecer o dispositivo.
    """
    device = BLEDevice(address, "Ulanzi Dial", None)
    error = None

    for kind in (None, "public", "random"):
        options = {"address_type": kind} if kind else {}
        client = BleakClient(device, winrt=options, **kwargs)
        try:
            await client.connect()
        except BleakDeviceNotFoundError as e:
            print(f"  tipo de endereço {kind or 'automático'}: não encontrado")
            error = e
            continue

        try:
            yield client
        finally:
            await client.disconnect()
        return

    raise error


async def run(address: str):
    disconnected = asyncio.Event()

    print(f"Conectando em {address}...")
    async with open_client(address, disconnected_callback=lambda _: disconnected.set()) as client:
        print("Conectado!")

        def on_notify(_sender, data: bytearray):
            handle_event(decrypt_frame(bytes(data)))

        async def heartbeat_loop():
            frame = encrypt_frame(HEARTBEAT_PLAIN)
            try:
                while True:
                    await client.write_gatt_char(WRITE_UUID, frame, response=True)
                    await asyncio.sleep(1.0)
            except Exception as e:
                print(f"Erro no heartbeat: {e}")
                disconnected.set()

        await client.start_notify(NOTIFY_UUID, on_notify)
        hb_task = asyncio.create_task(heartbeat_loop())
        print(f"Heartbeat ativo | toque longo = {LONG_PRESS_MS} ms")
        print("Pressione os botões... (Ctrl+C para sair)\n")

        try:
            await disconnected.wait()
            print("Dial desconectado.")
        finally:
            hb_task.cancel()
            detector.reset()
            if client.is_connected:
                await client.stop_notify(NOTIFY_UUID)


async def main():
    address = sys.argv[1] if len(sys.argv) > 1 else await find_dial()
    if not address:
        print("Abortando.")
        return
    await run(address)


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nSaindo...")
