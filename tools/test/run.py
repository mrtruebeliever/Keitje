#!/usr/bin/env python3
"""Checks the sounds on a computer: see test_synth.c and test_player.c."""
import os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(R + '/src/c/snd.c').read()
arrays = re.findall(r'static const SpeakerNote (\w+)\[\] = \{.*?\};', src, re.S)
code = '#define SI 0\n#define SQ 1\n#define TR 2\n#define SW 3\n#define REST(ms) {0, SI, ms, 0, 0}\n'
code += '\n'.join(m.group(0) for m in re.finditer(r'static const SpeakerNote \w+\[\] = \{.*?\};', src, re.S))
code += '\nstatic const struct { const char *name; const SpeakerNote *n; int c; } SOUND[] = {%s};\n#define N_SOUNDS %d\n' % (
    ', '.join('{"%s", %s, sizeof(%s) / sizeof(SpeakerNote)}' % (a, a, a) for a in arrays), len(arrays))
with tempfile.TemporaryDirectory() as t:
    open(t + '/sounds.h', 'w').write(code)
    bad = 0
    for name, extra in ('test_synth', sys.argv[1:]), ('test_player', []):
        subprocess.run(['gcc', '-O2', '-Wall', '-Wno-unused', '-fsanitize=address,undefined', '-I' + R + '/tools/test/stub', '-I' + R + '/src/c', '-I' + t,
                        R + '/tools/test/%s.c' % name, R + '/src/c/synth.c', '-lm', '-o', t + '/' + name], check=True)
        bad |= subprocess.run([t + '/' + name] + extra).returncode
    sys.exit(bad)
