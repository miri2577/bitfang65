"""Zählt die Schritte von bus.pio für Lese-, Treib- und Schreibzyklen (kleiner PIO-Simulator)."""
import re, sys
src = open(sys.argv[1]).read().splitlines()
prog, labels, wrap_t, wrap = [], {}, 0, None
for line in src:
    line = line.split(';')[0].strip()
    if not line or line.startswith('.program') or line.startswith('.side_set'):
        continue
    if line == '.wrap_target': wrap_t = len(prog); continue
    if line == '.wrap': wrap = len(prog) - 1; continue
    m = re.match(r'(?:public\s+)?(\w+):\s*(.*)', line)
    if m:
        labels[m.group(1)] = len(prog); line = m.group(2)
        if not line: continue
    d = re.search(r'\[(\d+)\]', line); delay = int(d.group(1)) if d else 0
    s = re.search(r'side\s+0b([01]+)', line).group(1)
    op = re.sub(r'side.*', '', line).strip()
    prog.append((op, int(s, 2), delay))
def run(rw, drive):
    pc, y, x, t, ev, last = wrap_t, 0, 0, 0, [], None
    while True:
        op, side, delay = prog[pc]
        if side != last: ev.append((t, f'side={side:03b}')); last = side
        npc = pc + 1
        a = op.split()
        if a[0] == 'set' and a[1] == 'y,': y = int(a[2])
        elif a[0] == 'set' and a[1] == 'pins,': ev.append((t, f'set pins {a[2]}'))
        elif a[0] == 'jmp':
            tgt = a[-1]
            if 'y--' in op:
                if y != 0: npc = labels[tgt]
                y -= 1
            elif 'pin' in op:
                if rw: npc = labels[tgt]
            elif '!x' in op:
                if x == 0: npc = labels[tgt]
            else: npc = labels[tgt]
        elif a[0] == 'out' and a[1] == 'x,': x = 1 if drive else 0
        elif a[0] in ('in', 'push', 'pull'): ev.append((t, op))
        t += 1 + delay
        if pc == wrap: npc = wrap_t
        pc = npc
        if pc == wrap_t: return t, ev
for name, rw, dr in (('Lesen ohne Antwort', 1, 0), ('Lesen, Pico treibt', 1, 1), ('Schreiben', 0, 0)):
    t, ev = run(rw, dr)
    print(f'{name}: {t} Schritte  ' + ', '.join(f'{a}:{b}' for a, b in ev))
print(len(prog), 'Befehle')
