#!/usr/bin/env python3
"""Reuse local prepared images when their inputs, tools and outputs are unchanged."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

TOOLS = ('prepare.py', 'link_libc.py', 'link_modules.py')
OUTPUTS = ('boot.bin', 'eboot.elf', 'entry.bin', 'analysis.json',
           'boot-libc.bin', 'libc-link.json', 'boot-linked.bin', 'link.json')


def file_stamp(path):
    stat = path.stat()
    return [stat.st_size, stat.st_mtime_ns, stat.st_ctime_ns]


def input_signature(game, scripts):
    inputs = [game / 'eboot.bin', game / 'sce_sys/param.sfo']
    inputs.extend(sorted((game / 'sce_module').iterdir()))
    return {
        'version': 1,
        'game': str(game.resolve()),
        'inputs': {str(p.relative_to(game)): file_stamp(p) for p in inputs if p.is_file()},
        'tools': {name: hashlib.sha256((scripts / name).read_bytes()).hexdigest()
                  for name in (*TOOLS, 'prepare_cached.py')},
    }


def output_signature(out):
    values = {name: file_stamp(out / name) for name in OUTPUTS}
    if any(value[0] == 0 for value in values.values()):
        raise ValueError('Empty prepared output')
    return values


def prepare_cached(game, out, *, scripts=None, runner=subprocess.run, enabled=True):
    game, out = Path(game).resolve(), Path(out).resolve()
    scripts = Path(scripts or Path(__file__).resolve().parent)
    out.mkdir(parents=True, exist_ok=True)
    cache_path = out / 'prepared-cache.json'
    # Two launches must not rebuild the shared images at the same time.
    with (out / '.prepare.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        signature = input_signature(game, scripts)
        try:
            cache = json.loads(cache_path.read_text())
            valid = cache['inputs'] == signature and cache['outputs'] == output_signature(out)
        except (OSError, ValueError, KeyError, TypeError):
            valid = False
        if enabled and valid:
            print('Preparation: reused verified local images (inputs and tools unchanged)', flush=True)
            return True
        # Never retain a successful marker if any preparation step fails.
        cache_path.unlink(missing_ok=True)
        started = time.monotonic()
        for tool in TOOLS:
            runner([sys.executable, str(scripts / tool), str(game), '--out', str(out)], check=True)
        if input_signature(game, scripts) != signature:
            raise RuntimeError('Preparation inputs changed while building; retry the launch')
        record = {'inputs': signature, 'outputs': output_signature(out)}
        temporary = cache_path.with_suffix('.json.tmp')
        temporary.write_text(json.dumps(record, indent=2) + '\n')
        os.replace(temporary, cache_path)
        print(f'Preparation: rebuilt local images in {time.monotonic()-started:.2f}s', flush=True)
        return False


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    prepare_cached(args.game, args.out, enabled=os.environ.get('BB_PREPARE_CACHE') != '0')
