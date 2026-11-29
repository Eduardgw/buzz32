import sys
import time
import numpy as np
import sounddevice as sd

SAMPLE_RATE = 44100

def note_to_freq(note):
    if note <= 0:
        return 0.0
    return 440.0 * (2.0 ** ((note - 69.0) / 12.0))

def parse_and_render_bin(bin_path):

    try:
        with open(bin_path, "rb") as f:
            data = f.read()
    except FileNotFoundError:
        print(f"Erro: Arquivo '{bin_path}' não encontrado.")
        return None, None

    buzzers = [{'freq': 0.0, 'vol': 0} for _ in range(9)]
    phases = [0.0] * 9
    pos = 0
    total_len = len(data)

    audio_chunks = []
    visual_events = []

    current_time_sec = 0.0
    ms_per_beat = 500

    while pos < total_len:
        cmd = data[pos]
        pos += 1

        if cmd == 0xF0:
            break

        # Mudança de BPM / Andamento
        elif cmd == 0xE0:
            ms_per_beat = (data[pos] << 8) | data[pos + 1]
            pos += 2
            if ms_per_beat > 0:
                bpm = int(60000 / ms_per_beat)
                visual_events.append((current_time_sec, 'BPM', bpm))

        elif (cmd & 0xF0) == 0x90:
            b_id = cmd & 0x0F
            note = data[pos]
            vol = data[pos + 1]
            pos += 2
            buzzers[b_id]['freq'] = note_to_freq(note)
            buzzers[b_id]['vol'] = vol

        elif (cmd & 0xF0) == 0x80:
            b_id = cmd & 0x0F
            buzzers[b_id]['freq'] = 0.0
            buzzers[b_id]['vol'] = 0

        elif cmd < 0x80:
            pausa_ms = (cmd << 8) | data[pos]
            pos += 1

            duration_sec = pausa_ms / 1000.0
            if duration_sec > 0:
                num_samples = int(SAMPLE_RATE * duration_sec)
                chunk = np.zeros(num_samples, dtype=np.float32)

                t_slice = np.arange(num_samples, dtype=np.float32) / SAMPLE_RATE

                # Sintetiza todos os buzzers ativos no fragmento
                for b_id, b in enumerate(buzzers):
                    freq = b['freq']
                    vol = b['vol']
                    if freq > 0 and vol > 0:
                        amp = (vol / 127.0) * 0.08
                        phase_acc = phases[b_id] + t_slice * freq
                        chunk += np.where((phase_acc % 1.0) < 0.5, amp, -amp)
                        phases[b_id] = (phase_acc[-1] + (1.0 / SAMPLE_RATE) * freq) % 1.0

                audio_chunks.append(chunk)
                current_time_sec += duration_sec

    if audio_chunks:
        full_audio_buffer = np.concatenate(audio_chunks)
    else:
        full_audio_buffer = np.zeros(0, dtype=np.float32)

    return full_audio_buffer, visual_events

def play_bin_pc(bin_path):
    print(f"--- Processando e sintetizando: {bin_path} ---")
    start_compile = time.perf_counter()

    audio_buffer, visual_events = parse_and_render_bin(bin_path)
    if audio_buffer is None or len(audio_buffer) == 0:
        print("Erro: Nenhum dado de áudio gerado.")
        return

    compile_time = (time.perf_counter() - start_compile) * 1000.0
    duration_total = len(audio_buffer) / SAMPLE_RATE
    print(f"Sintetizado em {compile_time:.2f} ms | Duração total: {duration_total:.2f}s")
    print("--- Iniciando Reprodução em Tempo Real ---")


    sd.play(audio_buffer, SAMPLE_RATE)
    start_play_time = time.perf_counter()

    event_idx = 0
    num_events = len(visual_events)

    try:
        while sd.get_stream().active:
            elapsed = time.perf_counter() - start_play_time

            # Dispara eventos visuais quando o tempo de áudio atinge o timestamp correto
            while event_idx < num_events and elapsed >= visual_events[event_idx][0]:
                ev_time, ev_type, ev_val = visual_events[event_idx]
                if ev_type == 'BPM':
                    print(f"\n[BPM: {ev_val}] ", end="", flush=True)
                event_idx += 1

            time.sleep(0.005)

        sd.wait()
        print("\n\nFim da reprodução.")

    except KeyboardInterrupt:
        sd.stop()
        print("\n\nParado")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Uso: python play_bin_pc.py data/musica.bin")
        sys.exit(1)

    play_bin_pc(sys.argv[1])