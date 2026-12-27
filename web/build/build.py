#!/usr/bin/env python3
"""Builds ../apps.js: all apps of the phone as one WebAssembly module.

Needs clang and wasm-ld (LLVM 15 or newer) and wasm-opt (binaryen, also as
"npm install binaryen"; set WASM_OPT to its path).

The C files in phone/ stay as they are. What can't be the same in a browser is
replaced here, and each replacement must match, so a change in phone/ is noticed."""
import base64, glob, gzip, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PHONE = os.path.join(HERE, '..', '..', 'phone')
APPS = 'home settings snake bricks g2048 mines calc calendar convert paint photos enhance pin timer battery notes books manga manhwa pip_app'.split()
NAMES = {'g2048': '2048', 'pip_app': 'PIP'}
O = tempfile.mkdtemp()

def read(*p):
    return open(os.path.join(PHONE, *p), encoding='utf-8').read()

system = read('system', 'system.c')

def piece(name):
    """One function (or table) of system.c, from its first line to the closing brace"""
    if name in WHOLE:
        start, end = WHOLE[name]
        i = system.index(start)
        return system[i:system.index(end, i)]
    for m in re.finditer(r'^(?:static|struct|enum) [^\n;=(]*\b%s\b(?: = \{|\(.*[^;\n])$' % re.escape(name), system, re.M):
        i = m.start()
        line = m.group(0)
        if line.rstrip().endswith('}'):         # all on one line
            return line + '\n'
        end = re.compile(r'^\};?\n', re.M).search(system, i)
        return system[i:end.end()]
    sys.exit('not in system.c: ' + name)

WHOLE = {
    'LOOKS': ('static struct nk_file look_file;', '/* ---- Apps ----'),
    'BACK': ('static int back_is_clock;', '/* What was chosen in Settings, for the time'),
    'LEFT': ('/* As the names in the look files.', '/* kept is 0 = Music'),
}

def swap(text, *pairs):
    for a, b in pairs:
        if text.count(a) < 1:
            sys.exit('not found any more: ' + a[:70])
        text = text.replace(a, b)
    return text

def host():
    t = open(os.path.join(HERE, 'host.c'), encoding='utf-8').read()
    def put(m):
        return '\n'.join(piece(n) for n in m.group(1).split())
    t = re.sub(r'/\*@ from system.c: (.*?) \*/', put, t)
    t = swap(t, ('static void recolour(void);\n', ''))
    ids = [a for a in APPS if a != 'enhance'] + ['gameboy', 'about']
    t = t.replace('/*@ declarations */', '\n'.join('void app_%s(const struct nk *);' % a for a in ids))
    t = t.replace('/*@ cases */', '\n'.join('\tcase %d: f = app_%s; break;' % (i, a) for i, a in enumerate(ids)))
    return t, ids

def write(name, text):
    os.makedirs(os.path.dirname(os.path.join(O, name)), exist_ok=True)
    open(os.path.join(O, name), 'w', encoding='utf-8').write(text)

text, ids = host()
write('host.c', text)
write('nk.h', read('nk.h'))
write('match.h', read('match.h'))
write('draw_part.h', read('system', 'draw_part.h'))
write('music_part.h', 'static const uint32_t music_part[] = { 0 };\n')
for f in os.listdir(os.path.join(PHONE, 'apps')):
    if f.endswith(('.h', '.c')):
        write('apps/' + f, read('apps', f).replace('"../nk.h"', '"nk.h"').replace('"../match.h"', '"match.h"'))
for f in ('phone_part.h', 'web_apps.c'):
    write('apps/' + f, open(os.path.join(HERE, f), encoding='utf-8').read())
write('apps/phone_memory.h', '#include "phone_part.h"\n')
write('apps/peanut_gb.h', read('gameboy', 'peanut_gb.h'))

def change(name, *pairs):
    p = os.path.join(O, 'apps', name)
    t = open(p, encoding='utf-8').read()
    open(p, 'w', encoding='utf-8').write(swap(t, *pairs))

change('home.c',
       ('#define PICTURE (*(uint16_t **)(0xF00CA968 + 36))', 'void *main_at(void);\n#define PICTURE ((uint16_t *)main_at())'),
       ('*(volatile uint32_t *)0xA0530004u = 0x13;', ';'))
change('battery.c',
       ('(*(volatile uint32_t *)0x7000A408)', '(nk->ms() / 700)'),
       ('((volatile uint32_t *)0x7000A418)', '((const uint32_t[2]){ 0x150, 0 })'),
       ('(*(volatile uint32_t *)0xA0180104 >> 15)', '(nk->ms() / 1000)'),
       ('(((volatile uint8_t *)*(volatile uint32_t *)0xF008D50C)[5])', '3'),
       ('((int (*)(void))0x10389341)', 'none'), ('((int (*)(void))0x1039E585)', 'none'),
       ('static struct { uint32_t sleeps', 'static int none(void) { return 0; }\nstatic struct { uint32_t sleeps'))
# Enhance is a part of its own on the phone, loaded into borrowed memory. Here it is linked in.
p = open(os.path.join(O, 'apps/photos.c'), encoding='utf-8').read()
i, j = p.index('/* One that stayed behind when a call'), p.index('/* What the left and the right key do')
p = p[:i] + 'int enhance(const struct nk *, struct photo *, uint32_t);\nstatic int better_one(struct photo *p, uint32_t turn) { return enhance(nk, p, turn); }\n\n' + p[j:]
write('apps/photos.c', swap(p, ('\tgive_back_old();\n', '')))
change('enhance.c', ('__attribute__((section(".text.app"))) ', ''), ('((void (*)(int))0x103A5C11)', '(void)'))
g = read('gameboy', 'engine.c')
i, j = g.index('#define fs_open'), g.index('enum { FS_READ_ONLY')
g = g[:i] + '#define light_on(n) ((void)0)\nvoid *main_at(void);\n#define layer_now(p) ((void)0)\n' + g[g.index('\n', j) + 1:]
write('apps/gb_engine.c', swap(g, ('typedef uint16_t wide;', 'typedef wchar wide;'),
      ('__attribute__((section(".text.engine"))) ', ''), ('block[-8] = (uint32_t)taken;', '(void)block;'),
      ('screen = *(uint16_t **)(layer + 36);', 'screen = main_at(); (void)layer;')))

FLAGS = '--target=wasm32 -O2 -ffreestanding -nostdlib -fno-strict-aliasing -fno-builtin -mbulk-memory -Wall -Wextra -Wno-unused -Wno-missing-field-initializers -Wno-initializer-overrides -Wno-incompatible-function-pointer-types'.split()
objects = []
def compile(src, *more):
    left = re.search(r'\(\*\)\([^)]*\)\)\s*0x[0-9A-F]{8}', open(os.path.join(O, src), encoding='utf-8').read())
    if left:
        sys.exit(src + ' still calls the phone itself: ' + left.group(0))
    o = os.path.join(O, os.path.basename(src) + '.o')
    subprocess.check_call(['clang', *FLAGS, *more, '-I' + O, '-I' + os.path.join(PHONE, 'gameboy', 'shim'), '-c', os.path.join(O, src), '-o', o])
    objects.append(o)

compile('host.c')
for a in APPS:
    compile('apps/%s.c' % a, '-Dapp=app_' + a, '-D__aeabi_uidiv=div_' + a, '-D__aeabi_uidivmod=mod_' + a)
compile('apps/gb_engine.c')
compile('apps/web_apps.c')
raw, out = os.path.join(O, 'raw.wasm'), os.path.join(O, 'apps.wasm')
subprocess.check_call(['wasm-ld', '--no-entry', '-z', 'stack-size=131072', '--stack-first', *objects, '-o', raw])
opt = os.environ.get('WASM_OPT') or shutil.which('wasm-opt') or sys.exit('wasm-opt is missing')
# Our apps wait in the middle of their code, a browser can't: Asyncify folds the stack up at each pause
subprocess.check_call([opt, '--enable-bulk-memory', '--asyncify', '--pass-arg=asyncify-imports@env.pause', '-O2', raw, '-o', out])
data = open(out, 'rb').read()
names = [NAMES.get(a, a.upper()) for a in ids]
with open(os.path.join(HERE, '..', 'apps.js'), 'w') as f:
    f.write('/* Made by build/build.py from phone/. */\nwindow.KIRA_APPS = %r;\nwindow.KIRA_WASM = "%s";\n' %
            (names, base64.b64encode(gzip.compress(data, 9, mtime=0)).decode()))
print(len(data), 'bytes of WebAssembly,', len(names), 'apps')
shutil.rmtree(O) if '-k' not in sys.argv else print(O)
