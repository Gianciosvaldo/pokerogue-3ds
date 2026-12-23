#!/usr/bin/env python3
"""Check the actual ARM startup stack symbol, including stripped builder ELFs."""
import argparse
import re
import struct
from pathlib import Path

MINIMUM = 512 * 1024

# Known nested reward calls. These are lower bounds, not a whole-program
# maximum: rejecting a sum over the startup stack catches a definite overflow.
REWARD_CALL_PATHS = (
    ('pr_reward_apply', 'pr_reward_apply_vitamin'),
    ('pr_reward_apply', 'pr_reward_apply_mint'),
    ('pr_reward_apply', 'fusion_calculate_stats'),
)

def check_reward_paths(frames, size):
    by_name = {}
    for amount, name in frames:
        # GCC may emit .constprop/.isra clones of a non-inlined helper.
        logical_name = name.rsplit(':', 1)[-1].split('.', 1)[0]
        by_name[logical_name] = max(amount, by_name.get(logical_name, 0))
    for path in REWARD_CALL_PATHS:
        if not all(name in by_name for name in path):
            raise ValueError(f'missing ARM reward stack record: {" -> ".join(path)}')
        amount = sum(by_name[name] for name in path)
        if amount >= size:
            raise ValueError(f'nested reward frames {" -> ".join(path)} require {amount} bytes')
        print(f'ARM reward frames: {" -> ".join(path)}: {amount} bytes')

# The deepest chain of direct calls from main, from GCC's -fcallgraph-info=su (one .ci file per object, next to the .o). A function reached
# only through a function pointer is not in it, and neither are the C library's and libctru's own frames, so this is a floor, not the
# whole stack: it exists because one pr_battle on the stack is 281 KB on the console (pr_reward_apply_vitamin, pr_reward_apply_mint,
# fusion_calculate_stats and clean_enemy_moveset hold one each), so a second such frame anywhere in a chain overflows 512 KB at once, and
# REWARD_CALL_PATHS above names only the pairs somebody thought of. The limit leaves a quarter of the stack for what the graph cannot see.
DEPTH_LIMIT_PERCENT = 75
NODE = re.compile(r'node: \{ title: "([^"]+)" label: "([^"]*)"')
EDGE = re.compile(r'edge: \{ sourcename: "([^"]+)" targetname: "([^"]+)"')

def read_call_graph(usage_dir):
    frames, calls = {}, {}
    files = sorted(usage_dir.glob('*.ci'))
    for file in files:
        for line in file.read_text().splitlines():
            node = NODE.match(line)
            if node:
                title, label = node.groups()
                parts = label.split('\\n')
                if len(parts) >= 3:
                    match = re.match(r'(\d+) bytes', parts[2])
                    frames[title] = int(match.group(1)) if match else 0
                continue
            edge = EDGE.match(line)
            if edge and edge.group(2) != '__indirect_call':
                calls.setdefault(edge.group(1), set()).add(edge.group(2))
    return files, frames, calls

def deepest_chain(frames, calls, root):
    """Worst sum of frame sizes along direct calls from root. A call back into a function on the current chain (recursion) is not followed."""
    best, active = {}, set()
    def walk(name):
        if name in best:
            return best[name]
        active.add(name)
        tail = (0, [])
        for callee in sorted(calls.get(name, ())):
            if callee not in active:
                candidate = walk(callee)
                if candidate[0] > tail[0]:
                    tail = candidate
        active.discard(name)
        best[name] = (frames.get(name, 0) + tail[0], [name] + tail[1])
        return best[name]
    return walk(root)

def check_call_depth(usage_dir, size):
    files, frames, calls = read_call_graph(usage_dir)
    if not files:
        raise ValueError('missing ARM call graph reports (*.ci): build with -fcallgraph-info=su')
    if 'main' not in frames:
        raise ValueError('main is not in the ARM call graph reports')
    amount, chain = deepest_chain(frames, calls, 'main')
    limit = size * DEPTH_LIMIT_PERCENT // 100
    shown = ' -> '.join(f'{name.rsplit(":", 1)[-1]} ({frames.get(name, 0)})' for name in chain if frames.get(name, 0) >= 1024)
    print(f'ARM direct-call depth from main: {amount} bytes over {len(chain)} calls, limit {limit} ({DEPTH_LIMIT_PERCENT}% of {size}); frames of 1 KB or more: {shown}')
    if amount > limit:
        raise ValueError(f'direct-call depth from main is {amount} bytes, over {limit} ({DEPTH_LIMIT_PERCENT}% of the {size} byte stack)')

def stack_size(path):
    data = path.read_bytes()
    if data[:6] != b'\x7fELF\x01\x01' or struct.unpack_from('<H', data, 18)[0] != 40:
        raise ValueError('expected a little-endian ELF32 ARM executable')
    offset = struct.unpack_from('<I', data, 32)[0]
    width, count = struct.unpack_from('<HH', data, 46)
    sections = [struct.unpack_from('<10I', data, offset + i * width) for i in range(count)]
    for section in sections:
        if section[1] != 2:  # SHT_SYMTAB, retained by strip --strip-debug
            continue
        strings = sections[section[6]]
        names = data[strings[4]:strings[4] + strings[5]]
        for pos in range(section[4], section[4] + section[5], section[9]):
            name, address, size, info, _, index = struct.unpack_from('<IIIBBH', data, pos)
            if names[name:].split(b'\0', 1)[0] != b'__stacksize__':
                continue
            if info >> 4 != 1 or (info & 15) != 1 or size != 4 or index >= len(sections):
                raise ValueError('__stacksize__ must be the app\'s strong 32-bit startup override')
            storage = sections[index]
            if not storage[3] <= address <= storage[3] + storage[5] - 4:
                raise ValueError('startup stack symbol is outside its data section')
            return struct.unpack_from('<I', data, storage[4] + address - storage[3])[0]
    raise ValueError('missing __stacksize__ symbol')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('elf', type=Path)
    parser.add_argument('--usage-dir', type=Path)
    args = parser.parse_args()
    try:
        size = stack_size(args.elf)
        if size < MINIMUM:
            raise ValueError(f'ARM startup stack {size} bytes is below {MINIMUM}')
        print(f'ARM startup stack: strong override, {size} bytes')
        if args.usage_dir:
            frames = []
            for file in args.usage_dir.glob('*.su'):
                for line in file.read_text().splitlines():
                    fields = line.split('\t')
                    if len(fields) != 3 or fields[2] != 'static':
                        raise ValueError(f'unbounded/unrecognized compiler stack record: {line}')
                    frames.append((int(fields[1]), fields[0]))
            if not frames:
                raise ValueError('missing ARM compiler stack-usage reports')
            amount, function = max(frames)
            if amount >= size:
                raise ValueError(f'single frame {function} requires {amount} bytes')
            print(f'ARM frames checked: {len(frames)}; largest {amount} bytes ({function})')
            check_reward_paths(frames, size)
            check_call_depth(args.usage_dir, size)
    except (ValueError, IndexError, struct.error, OSError) as error:
        parser.exit(1, f'3DS stack check failed: {error}\n')

if __name__ == '__main__':
    main()
