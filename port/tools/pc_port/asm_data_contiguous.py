#!/usr/bin/env python3
"""Post-pass of asm_data_to_c.py: keeps neighbouring byte tables contiguous, as on the DS.

The matching C often walks interleaved tables whose columns are separate labels
(X at +0, Y at +2, ...; "element" bigger than the label). asm_data_to_c.py gives every
label its own 8-aligned array, which breaks that. For the files listed below each run of
adjacent raw labels becomes one blob; the labels are assembler aliases into it.

usage: asm_data_contiguous.py   (from the repo root, after asm_data_to_c.py; idempotent)
"""
import re

FILES = """battle_anim battle_arcade_game_board battle_castle dowsing_mchn gts palpad plaza_game
plaza_game_mime_jr_top pokeathlon_goal_roll_cpu_ro pokeathlon_hurdle_dash_ro spin_trade touchscreen_menu
wifi_plaza_map_ro wifi_setup_screens_ro wireless_trade_select_mon wobbuffet_pop""".split()
GEN = 'src/platform_pc/generated/asm_data/'
SYM = re.compile(r'__attribute__\(\(aligned\(8\)\)\) (const )?unsigned char (\w+)\[(\d+)\] = \{\n(.*?)\n\};\n', re.S)
MACRO = '''
/* label NAME = byte OFF of BLOB (tables that are adjacent on the DS stay adjacent) */
#ifdef __ELF__
#define PCALIAS(name, blob, off, size) __asm__(".globl " PCSYM(name) "\\n.set " PCSYM(name) ", " PCSYM(blob) "+" #off "\\n.type " PCSYM(name) ", %object\\n.size " PCSYM(name) ", " #size "\\n")
#else
#define PCALIAS(name, blob, off, size) __asm__(".globl " PCSYM(name) "\\n.set " PCSYM(name) ", " PCSYM(blob) "+" #off "\\n")
#endif

'''


def asm_labels(path):
    """[(label, must_break_before, align)] in source order"""
    out, brk, align = [], True, 1
    for line in open(path, encoding='utf-8', errors='replace'):
        t = line.split('@')[0].split(';')[0].strip()
        m = re.match(r'^(\w+):', t)
        if m:
            out.append((m.group(1), brk, align))
            brk, align = False, 1
        elif re.match(r'^\.(rodata|data|bss|section|text|sdata)\b', t):
            brk = True
        else:
            m = re.match(r'^\.(balign|align)\s+(\w+)', t)
            if m:
                n = int(m.group(2), 0)
                align = n if m.group(1) == 'balign' else 1 << n
    return out


def main():
    for base in FILES:
        name = base[:-3] + '_rodata' if base.endswith('_ro') else base + '_data'
        path = GEN + name + '_raw.c'
        text = open(path).read()
        if 'PCALIAS' in text:
            print(path, 'already done')
            continue
        src = re.search(r'Generated from (\S+\.s)', text).group(1)
        syms = {m.group(2): (bool(m.group(1)), int(m.group(3)), m.group(4), m) for m in SYM.finditer(text)}
        runs, cur = [], None
        for label, brk, align in asm_labels(src):
            if label not in syms:
                cur = None      # a pointer table (typed file): its size differs on 64-bit
                continue
            const, size, body, _ = syms[label]
            if cur is None or brk or cur['const'] != const:
                cur = {'const': const, 'syms': [], 'len': 0}
                runs.append(cur)
            pad = -cur['len'] % align
            cur['syms'].append((label, cur['len'] + pad, size, pad, body))
            cur['len'] += pad + size
        seen = {s[0] for r in runs for s in r['syms']}
        assert seen == set(syms), (path, set(syms) - seen)
        first = min(m.start() for *_, m in syms.values())
        rest = SYM.sub('', text[first:]).strip()
        out = [text[:first].rstrip('\n').replace('asm_data_to_c.py - do', 'asm_data_to_c.py + asm_data_contiguous.py - do'), '\n', MACRO]
        for i, r in enumerate(runs):
            blob = f'pcblob_{name}_{i}'
            out.append(f'__attribute__((aligned(8), used)) {"const " if r["const"] else ""}unsigned char {blob}[{r["len"]}] = {{\n')
            for label, off, size, pad, body in r['syms']:
                if pad:
                    out.append('    ' + '0x00, ' * (pad - 1) + '0x00,\n')
                out.append(f'    /* {label} */\n{body}\n')
            out.append('};\n')
            out += [f'PCALIAS({label}, {blob}, {off}, {size});\n' for label, off, size, _, _ in r['syms']]
            out.append('\n')
        if rest:
            out.append(rest + '\n')
        open(path, 'w', newline='\n').write(''.join(out))
        print(path, len(syms), 'labels in', len(runs), 'runs', 'rest', len(rest))


main()
