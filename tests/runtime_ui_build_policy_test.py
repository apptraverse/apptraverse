"""Verify the generated Ninja graph for the applications and their supply exporters."""
from pathlib import Path
import sys


build = Path(sys.argv[1])
ninja = (build / 'build.ninja').read_text().replace('\\', '/')
rules = ninja.splitlines()
cache = (build / 'CMakeCache.txt').read_text().splitlines()
debug = any(line.startswith('CMAKE_BUILD_TYPE:') and line.endswith('=Debug')
            for line in cache)


def object_rules(target):
    return [line for line in rules
            if line.startswith('build ') and f'{target}.dir/' in line and '.obj:' in line]


for target in ('win32_main_window_runtime_demo', 'win32_dynamic_objects_demo'):
    application = object_rules(target)
    consumer = object_rules(f'{target}_load_only')
    for objects in (application, consumer):
        assert any('runtime_ui_main.cpp' in line for line in objects), target
        assert any('runtime_ui_model.cpp' in line for line in objects), target
        assert all('runtime_ui_export_main.cpp' not in line for line in objects), target
    assert any('runtime_ui_supply.cpp' in line for line in application) == debug, target
    assert all('runtime_ui_supply.cpp' not in line for line in consumer), target

    if debug:
        exporter = f'{target}_supply_exporter'
        objects = object_rules(exporter)
        assert any('runtime_ui_export_main.cpp' in line for line in objects), exporter
        assert any('runtime_ui_supply.cpp' in line for line in objects), exporter
        assert all('runtime_ui_main.cpp' not in line for line in objects), exporter
        assert any(line.startswith('build ') and ': CUSTOM_COMMAND ' in line
                   and 'embedded_distilled_runtime_ui_supply.h' in line
                   and f'{exporter}.exe' in line for line in rules), exporter
        commands = [line for line in rules if line.lstrip().startswith('COMMAND =')
                    and f'{exporter}.exe' in line]
        assert commands and all('--distill-only' not in line for line in commands), exporter

print('PASS generated Runtime UI application, consumer and supply build rules')
