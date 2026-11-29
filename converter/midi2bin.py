import mido
import sys
import os
import re

def parse_note_to_midi(note_str):
    if isinstance(note_str, int):
        return note_str
    notes = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
    match = re.match(r"([A-G]#?)(-?\d+)", str(note_str))
    if not match:
        return 0
    name, octave = match.groups()
    return (int(octave) + 1) * 12 + notes.index(name)

def filter_and_optimize_notes(raw_notes):
    optimized = []

    # Sepração das notas para a bateria
    has_drums = any(note['channel'] == 9 for note in raw_notes)

    # Auto Gain
    melodic_notes = [n for n in raw_notes if n['channel'] != 9]
    max_vel = max([n['velocity'] for n in melodic_notes], default=127)

    if max_vel == 0:
        max_vel = 1

    gain = 127.0 / max_vel

    for note in raw_notes:
        start = note['start_ms']
        end = note['end_ms']
        midi_val = parse_note_to_midi(note['note'])
        velocity = note['velocity']
        channel = note['channel']
        duracao = end - start

        priority = 5

        if channel == 9:
            # Filtro da Bateria
            velocity = max(50, min(velocity, 127))

            if midi_val in [38, 40]:  # Snare 587 Hz
                midi_val = 74
                end = start + 60
                priority = 1
            elif midi_val in [35, 36]:  # Kick 123 Hz
                midi_val = 47
                end = start + 50
                priority = 2
            elif midi_val in [42, 44, 46, 49, 51, 52, 53, 55, 57]:  # Cymbals
                midi_val = 99
                end = start + 20
                priority = 4
            else:  # Outros
                midi_val = 62
                end = start + 40
                priority = 3

        else:
            # Filtros da Bateria
            velocity = int(velocity * gain)

            if duracao > 30:
                end = end - 15
            elif duracao > 10:
                end = end - 5

            if end - start < 5:
                continue

            if has_drums:
                velocity = int(velocity * 0.7)
                velocity = max(10, min(velocity, 85))
            else:
                velocity = int(velocity * 0.9)
                velocity = max(10, min(velocity, 110))

            if midi_val < 45:
                midi_val += ((44 - midi_val) // 12 + 1) * 12
            elif midi_val > 96:
                midi_val -= ((midi_val - 97) // 12 + 1) * 12

        optimized.append({
            'start_ms': start,
            'end_ms': end,
            'note': note['note'],
            'midi': midi_val,
            'velocity': velocity,
            'channel': channel,
            'priority': priority
        })

    return optimized

def distribute_notes_by_pitch(notes_list, num_buzzers):
    if not notes_list or num_buzzers <= 0:
        return []

    sorted_notes = sorted(notes_list, key=lambda x: (x['start_ms'], x['priority']))
    buzzer_free_at = [0] * num_buzzers

    has_drums = any(n['channel'] == 9 for n in sorted_notes)
    drum_buzzer = 0
    melodic_start = 1 if (num_buzzers > 1 and has_drums) else 0
    melodic_count = num_buzzers - melodic_start

    melodic_notes = [n for n in sorted_notes if n['channel'] != 9]
    unique_pitches = sorted({n['midi'] for n in melodic_notes})
    total_unique = len(unique_pitches)

    pitch_to_buzzer = {}
    if total_unique > 0:
        for i, pitch in enumerate(unique_pitches):
            idx = min(int((i / total_unique) * melodic_count), melodic_count - 1)
            pitch_to_buzzer[pitch] = melodic_start + idx

    final_notes = []

    for note in sorted_notes:
        start_time = note['start_ms']

        if note['channel'] == 9:
            if buzzer_free_at[drum_buzzer] > start_time:
                continue
            chosen_buzzer = drum_buzzer

        else:
            if total_unique == 0:
                continue

            target_buzzer = pitch_to_buzzer[note['midi']]

            if sum(1 for t in buzzer_free_at[melodic_start:] if t > start_time) >= melodic_count:
                continue

            chosen_buzzer = None
            if buzzer_free_at[target_buzzer] <= start_time:
                chosen_buzzer = target_buzzer
            else:
                for offset in range(1, melodic_count):
                    for candidate in (target_buzzer - offset, target_buzzer + offset):
                        if melodic_start <= candidate < num_buzzers and buzzer_free_at[candidate] <= start_time:
                            chosen_buzzer = candidate
                            break
                    if chosen_buzzer is not None:
                        break

                if chosen_buzzer is None:
                    chosen_buzzer = min(range(melodic_start, num_buzzers), key=lambda b: buzzer_free_at[b])

        note['buzzer'] = chosen_buzzer
        buzzer_free_at[chosen_buzzer] = note['end_ms']
        final_notes.append(note)

    return final_notes

def convert_midi_to_bin(midi_path, num_buzzers):
    try:
        mid = mido.MidiFile(midi_path)
    except Exception as e:
        print(f"Erro ao abrir o arquivo MIDI: {e}")
        return

    current_time = 0.0
    events_raw = []

    for msg in mid:
        current_time += msg.time
        if msg.type in ('note_on', 'note_off', 'set_tempo', 'control_change'):
            events_raw.append((current_time, msg))

    active_notes = {}
    raw_notes = []
    tempo_events = []

    channel_vol = {i: 127 for i in range(16)}
    channel_exp = {i: 127 for i in range(16)}

    for time, msg in events_raw:
        if msg.type == 'set_tempo':
            tempo_events.append({
                'time': int(time * 1000),
                'type': 'TEMPO',
                'ms_per_beat': int(msg.tempo / 1000)
            })
            continue

        if msg.type == 'control_change':
            if msg.control == 7:
                channel_vol[msg.channel] = msg.value
            elif msg.control == 11:
                channel_exp[msg.channel] = msg.value
            continue

        key = (msg.channel, msg.note)
        if msg.type == 'note_on' and msg.velocity > 0:
            vol_factor = channel_vol[msg.channel] / 127.0
            exp_factor = channel_exp[msg.channel] / 127.0
            real_velocity = int(msg.velocity * vol_factor * exp_factor)

            if key not in active_notes:
                active_notes[key] = []
            active_notes[key].append((time, real_velocity))

        elif msg.type == 'note_off' or (msg.type == 'note_on' and msg.velocity == 0):
            if key in active_notes and len(active_notes[key]) > 0:
                start_time, velocity = active_notes[key].pop(0)

                raw_notes.append({
                    'start_ms': int(start_time * 1000),
                    'end_ms': int(time * 1000),
                    'note': msg.note,
                    'velocity': velocity,
                    'channel': msg.channel
                })

                if not active_notes[key]:
                    del active_notes[key]

    if not any(e['time'] == 0 for e in tempo_events):
        tempo_events.append({'time': 0, 'type': 'TEMPO', 'ms_per_beat': 500})

    optimized_notes = filter_and_optimize_notes(raw_notes)
    distributed_notes = distribute_notes_by_pitch(optimized_notes, num_buzzers)

    all_events = list(tempo_events)
    for n in distributed_notes:
        all_events.append({'time': n['start_ms'], 'type': 'ON', 'buzzer': n['buzzer'], 'note': n['midi'], 'vel': n['velocity']})
        all_events.append({'time': n['end_ms'], 'type': 'OFF', 'buzzer': n['buzzer']})

    def sort_priority(event):
        priorities = {'TEMPO': 0, 'OFF': 1, 'ON': 2}
        return priorities.get(event['type'], 3)

    all_events.sort(key=lambda x: (x['time'], sort_priority(x)))

    byte_array = bytearray()
    last_time = 0

    for ev in all_events:
        delta_ms = ev['time'] - last_time

        while delta_ms > 0:
            chunk = min(delta_ms, 32767)
            byte_array.extend([(chunk >> 8) & 0x7F, chunk & 0xFF])
            delta_ms -= chunk

        last_time = ev['time']

        if ev['type'] == 'TEMPO':
            byte_array.extend([0xE0, (ev['ms_per_beat'] >> 8) & 0xFF, ev['ms_per_beat'] & 0xFF])
        elif ev['type'] == 'ON':
            byte_array.extend([0x90 | (ev['buzzer'] & 0x0F), ev['note'], ev.get('vel', 100)])
        elif ev['type'] == 'OFF':
            byte_array.append(0x80 | (ev['buzzer'] & 0x0F))

    byte_array.append(0xF0)

    output_dir = "data"
    os.makedirs(output_dir, exist_ok=True)
    base_name = os.path.splitext(os.path.basename(midi_path))[0]
    out_path = os.path.join(output_dir, f"{base_name}.bin")

    with open(out_path, "wb") as f:
        f.write(byte_array)

    print(f"Sucesso! Notas brutas: {len(raw_notes)} | Após Otimização e Poda: {len(distributed_notes)}")
    print(f"Binário salvo em: {out_path} ({len(byte_array)} bytes)")

if __name__ == "__main__":
    if len(sys.argv) < 3:
        print("Uso: python midi2bin.py <arquivo.mid> <num_de_buzzers>")
        sys.exit(1)
    convert_midi_to_bin(sys.argv[1], int(sys.argv[2]))