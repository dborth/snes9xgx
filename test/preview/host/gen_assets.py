#!/usr/bin/env python3
# Turns data files into assembler (.incbin) and headers, as Makefile.linux's bin2o does.
# usage: gen_assets.py <out dir> <data dir>...
import glob, os, re, subprocess, sys

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
header = 'msgid ""\nmsgstr "Content-Type: text/plain; charset=UTF-8\\n"\n\n'
asm = []
for folder in sys.argv[2:]:
    for path in sorted(glob.glob(folder + '/*')):
        name, ext = os.path.splitext(os.path.basename(path))
        if ext not in ('.png', '.ttf', '.ogg', '.pcm', '.lang'):
            continue
        if ext == '.lang':
            text = open(path, encoding='utf-8').read().replace('\r', '')
            if 'charset=' not in text:
                text = header + text
            path, ext = os.path.join(out, name + '.mo'), '.mo'
            subprocess.run(['msgfmt', '--no-hash', '-o', path, '-'], input=text.encode(), check=True)
        s = re.sub(r'\W', '_', name + ext)
        open(f'{out}/{s}.h', 'w').write(
            f'#pragma once\n#include <stdint.h>\n#ifdef __cplusplus\nextern "C" {{\n#endif\n'
            f'extern const uint8_t {s}[];\nextern const uint8_t {s}_end[];\nextern const uint32_t {s}_size;\n'
            f'#ifdef __cplusplus\n}}\n#endif\n')
        asm.append(f'.balign 32\n.global {s}\n{s}: .incbin "{os.path.abspath(path)}"\n.global {s}_end\n{s}_end:\n'
                   f'.balign 4\n.global {s}_size\n{s}_size: .long {s}_end - {s}\n')
open(out + '/assets.s', 'w').write('.section .rodata\n' + ''.join(asm) + '.section .note.GNU-stack,"",@progbits\n')
