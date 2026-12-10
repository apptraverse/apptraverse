"""Build the browser bridge against the pinned AppTraverse Æthernet web build."""
import argparse
from pathlib import Path
import shlex
import shutil
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument('--cached-build', type=Path, required=True)
parser.add_argument('--apptraverse', type=Path, required=True)
parser.add_argument('--emxx', type=Path, required=True)
parser.add_argument('--out', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parent
args.out.mkdir(parents=True, exist_ok=True)
cache = args.cached_build.resolve()
ninja = (cache / 'build.ninja').read_text(encoding='utf-8')
point = ninja.index('aether_app.cpp.o:')
block = ninja[ninja.rfind('\nbuild ', 0, point):ninja.index('\n\n', point)]
settings = {}
for line in block.splitlines():
    if ' = ' in line:
        name, value = line.strip().split(' = ', 1)
        settings[name] = shlex.split(value)
archives = ['aether-client-cpp-build/libaether.a', 'libbcrypt-build/libbcrypt.a',
            'libsodium-build/libsodium.a', 'libhydrogen-build/libhydrogen.a',
            'aether-objects-build/libaether-objects.a', 'aether-tele-build/libaether-tele.a']
lifecycle = args.apptraverse / 'examples' / 'update_lab'
sources = [root / 'bridge.cpp', root.parent / 'native' / 'transport.cpp', lifecycle / 'wire.cpp']
command = [
    str(args.emxx), *(str(source) for source in sources), '-o', str(args.out.resolve() / 'note-aether.js'),
    '-std=c++20', '-pthread', '-fno-rtti', '-fno-exceptions', '-O1', '-g0',
    *settings['DEFINES'], *settings['INCLUDES'], '-I' + str(lifecycle), '-I' + str(args.apptraverse / 'include'),
    str(cache / 'libapptraverse.a'), *(str(cache / '_deps' / name) for name in archives),
    '-lwebsocket.js', '-lidbfs.js', '-sFORCE_FILESYSTEM=1', '-sMODULARIZE=1',
    '-sEXPORT_NAME=CreateNoteModule', '-sENVIRONMENT=web,worker',
    '-sALLOW_MEMORY_GROWTH=1', '-sINITIAL_MEMORY=134217728', '-sMAXIMUM_MEMORY=1073741824',
    '-sSTACK_SIZE=8388608', '-sDEFAULT_PTHREAD_STACK_SIZE=8388608', '-sPTHREAD_POOL_SIZE=1',
    '-sEXIT_RUNTIME=0', '-sEXPORTED_RUNTIME_METHODS=["FS","IDBFS","ccall"]',
    '-sEXPORTED_FUNCTIONS=["_main","_malloc","_free"]',
]
subprocess.run(command, check=True)
for name in ('index.html', 'panel.js'):
    shutil.copy2(root / name, args.out)
