"""Generate large-systems.txt, the RetroFE-Large systems recipe, from the OneSauce share.

Every system of the share (a folder of content/retrofe/collections with a roms
folder) whose OneSauce launchers include one RetroFE can install on Windows (a
RetroArch core in the buildbot's index, or a download Manage offers) becomes a
section of the recipe: install that core or emulator if it's missing, add the
system at the top level with OneSauce's extensions unless it exists, then Add
games from the share with subfolders, artwork and metadata. Smallest roms folder
first, so the most systems are done soonest. The others are listed at the top
with the reason. Only names, extensions and launcher names are written.

    python3 make_large_recipe.py --onesauce SHARE --core-index FILE [--sizes FILE | --no-sizes]

The core index is https://buildbot.libretro.com/nightly/windows/x86_64/latest/.index-extended
(lines "date crc <core>_libretro.dll.zip"). Measuring the roms folders over the
network takes minutes; --sizes reads them from a file instead (tab-separated:
total MB, roms MB, rom count, system).
"""
import argparse
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.join(HERE, 'large-systems.txt')
DEFAULT_FROM = r'\\JOHN-DESKTOP\OneSauce'

# OneSauce's lr-<x> launchers whose RetroArch core has another name on the buildbot
CORE_RENAMES = {
    'genesisplusgx': 'genesis_plus_gx',
    'km_ludicrousn64_xtreme_amped': 'mupen64plus_next',
    'km_potator': 'potator',
    'fake08': 'retro8',
    'uae4arm': 'puae2021',
    'vb': 'mednafen_vb',
    'xmil': 'x1',
}
# Launchers that aren't lr-: a download Manage offers (its package id and the
# launcher its install makes, Downloads/Emulators.cpp), or a core standing in
EMULATORS = {
    'ppsspp': ('emulator-ppsspp', 'PPSSPP'),
    'flycast': ('emulator-flycast', 'Flycast'),
}
CORE_STAND_INS = {'drastic': 'melonds'}
# Systems that aren't games RetroFE launches through an emulator it installs
SKIPPED_SYSTEMS = {
    'Jukebox': 'music and videos played by RetroFE itself, not a system',
    'OpenBOR': 'OpenBOR games run in their own engine, which Manage does not download',
}

# Generous limits, in seconds: a core downloads in moments; counting a big
# folder over the network takes minutes and copying it an hour or more
CORE_WAIT = 900
EMULATOR_WAIT = 1800
COUNT_WAIT = 3600
COPY_WAIT = 6 * 3600


def read_conf(path):
    """key = value lines of a RetroFE .conf file (comments and blank lines skipped; the last one wins)."""
    values = {}
    with open(path, encoding='utf-8-sig', errors='replace') as f:
        for line in f:
            line = line.strip()
            if not line or line.startswith('#') or '=' not in line:
                continue
            key, value = line.split('=', 1)
            values[key.strip()] = value.strip()
    return values


def read_core_index(path):
    """The core names of a buildbot .index-extended."""
    cores = set()
    with open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            fields = line.split()
            if fields and fields[-1].endswith('_libretro.dll.zip'):
                cores.add(fields[-1][:-len('_libretro.dll.zip')])
    return cores


def read_sizes(path):
    """System -> roms size, from a tab-separated file: total MB, roms MB, rom count, system."""
    sizes = {}
    with open(path, encoding='utf-8-sig') as f:
        for line in f:
            fields = line.rstrip('\r\n').split('\t')
            if len(fields) < 4 or not fields[3]:
                continue
            try:
                sizes[fields[3]] = float(fields[1] or 0) * 1024 * 1024
            except ValueError:
                continue
    return sizes


def measure(folder):
    """The bytes of the files under folder."""
    total = 0
    for parent, _, files in os.walk(folder):
        for name in files:
            try:
                total += os.path.getsize(os.path.join(parent, name))
            except OSError:
                pass
    return total


def normalise_extensions(text):
    """'cue, chd,zip,zip' -> 'cue,chd,zip': spaces dropped, a repeat (same case) dropped, as Manage does."""
    result = []
    for value in text.replace(';', ',').split(','):
        value = value.strip().lstrip('.')
        if value and value not in result:
            result.append(value)
    return ','.join(result)


def choose(launchers, cores):
    """The first launcher RetroFE can install: ('core', name, launcher) or ('emulator', (id, launcher name), launcher), or None."""
    for launcher in launchers:
        if not launcher or '%' in launcher:
            continue
        if launcher.startswith('lr-'):
            core = CORE_RENAMES.get(launcher[3:], launcher[3:])
            if core in cores:
                return ('core', core, launcher)
        elif launcher in EMULATORS:
            return ('emulator', EMULATORS[launcher], launcher)
        elif CORE_STAND_INS.get(launcher) in cores:
            return ('core', CORE_STAND_INS[launcher], launcher)
    return None


def read_systems(onesauce):
    """Each system with a roms folder: (name, its launchers, its extensions), by name."""
    content = os.path.join(onesauce, 'content', 'retrofe', 'collections')
    settings = os.path.join(onesauce, 'appdata', 'retrofe', 'collections')
    systems = []
    for name in sorted(os.listdir(content), key=str.lower):
        if not os.path.isdir(os.path.join(content, name, 'roms')):
            continue
        conf = os.path.join(settings, name, 'settings.conf')
        values = read_conf(conf) if os.path.isfile(conf) else {}
        launchers = [value.strip() for value in values.get('launcher', '').split(',') if value.strip()]
        systems.append((name, launchers, values.get('list.extensions', '')))
    return systems


def plan(systems, cores, sizes=None):
    """(added, skipped): added as dicts in the order the recipe runs them, skipped as (name, reason) by name."""
    added, skipped = [], []
    for name, launchers, extensions in systems:
        if name in SKIPPED_SYSTEMS:
            skipped.append((name, SKIPPED_SYSTEMS[name]))
            continue
        chosen = choose(launchers, cores)
        if not chosen:
            listed = ', '.join(launchers) if launchers else 'none'
            skipped.append((name, f'no launcher RetroFE can install on Windows (OneSauce: {listed})'))
            continue
        if not normalise_extensions(extensions):
            skipped.append((name, 'OneSauce lists no extensions for it'))
            continue
        added.append(dict(name=name, kind=chosen[0], target=chosen[1], launcher=chosen[2],
                          extensions=normalise_extensions(extensions), size=None if sizes is None else sizes.get(name, 0)))
    if sizes is not None:
        added.sort(key=lambda system: (system['size'], system['name'].lower()))
    return added, skipped


def describe_size(size):
    return f'{size / (1024 ** 3):.1f} GB' if size >= 1024 ** 3 else f'{size / (1024 ** 2):.0f} MB'


def recipe(added, skipped, from_root, how):
    """The recipe's text."""
    lines = [
        '# RetroFE-Large, part 2: the OneSauce systems, each at the top level with its',
        '# games, artwork and metadata copied from the share. Runs after starter.txt',
        '# and large-emulators.txt.',
        '#',
        '# Generated by Scripts/test-build/automation/make_large_recipe.py: change',
        '# that and generate it again rather than editing this file.',
        f'#   {how}',
        '#',
        '# A system already there is not added again and Add games copies only new',
        '# games, so running this again finishes what is missing. A failure counts and',
        '# the recipe goes on with the next system.',
        '#',
    ]
    total = sum(system['size'] or 0 for system in added)
    sized = any(system['size'] is not None for system in added)
    lines.append(f'# {len(added)} systems, ' + (f'smallest roms folder first, {describe_size(total)} of roms in all.' if sized else 'in name order.'))
    if skipped:
        lines += ['#', f'# Not added ({len(skipped)}):']
        lines += [f'#   {name}: {reason}' for name, reason in skipped]
    lines += ['', 'on-error continue', '',
              '# The core and emulator screens need libretro\'s list of cores and the',
              '# releases on GitHub, which opening the lists reads',
              'section Lists', 'open download-cores', 'wait 300', 'open download-emulators', 'wait 300']
    for system in added:
        name = system['name']
        about = f"core {system['target']}" if system['kind'] == 'core' else f"the {system['target'][1]} download"
        size = f", {describe_size(system['size'])} of roms" if system['size'] is not None else ''
        lines += ['', f"# {name}: {about} (OneSauce's {system['launcher']}){size}", f'section {name}']
        if system['kind'] == 'core':
            lines.append(f"open download-core core={system['target']}")
            wait = CORE_WAIT
        else:
            lines.append(f"open download-emulator id={system['target'][0]}")
            wait = EMULATOR_WAIT
        lines += ['if download:canInstall yes', '  action download.install', f'  wait {wait}', 'end',
                  'expect download:isInstalled yes',
                  'capture launcher download:launcher',
                  'open system-add',
                  f'set system:addName {name}',
                  'if-not system:addNameTaken yes',
                  '  set system:addLauncher ${launcher}',
                  f"  set system:addExtensions {system['extensions']}",
                  '  set system:addMenu Main',
                  '  action system.create',
                  '  wait',
                  'end',
                  f'open system-add-games "id={name}"',
                  'set system:importSubfolders yes',
                  'set system:importArtwork yes',
                  'set system:importMetadata yes',
                  'set system:importFrom ' + '\\'.join([from_root.rstrip('\\'), 'content', 'retrofe', 'collections', name, 'roms']),
                  f'wait {COUNT_WAIT}',
                  'action system.copyGames',
                  f'wait {COPY_WAIT}',
                  'expect system:importComplete yes']
    lines += ['', '# Back on the hub', 'section Done', 'open manage', 'expect system:hasSystems yes']
    return '\n'.join(lines) + '\n'


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('--onesauce', required=True, help='the OneSauce share (read only)')
    parser.add_argument('--core-index', required=True, help="the buildbot's Windows .index-extended")
    parser.add_argument('--from-root', default=DEFAULT_FROM, help='the share as RetroFE on the PC reaches it (default %(default)s)')
    sizes = parser.add_mutually_exclusive_group()
    sizes.add_argument('--sizes', help='the roms folders\' sizes from a file instead of measuring them')
    sizes.add_argument('--no-sizes', action='store_true', help='keep name order, measuring nothing')
    parser.add_argument('--out', default=DEFAULT_OUT, help='the recipe written (default large-systems.txt beside this script; - for stdout)')
    args = parser.parse_args(argv)

    cores = read_core_index(args.core_index)
    systems = read_systems(args.onesauce)
    how = 'make_large_recipe.py --onesauce SHARE --core-index FILE'
    if args.no_sizes:
        sizes = None
        how += ' --no-sizes'
    elif args.sizes:
        sizes = read_sizes(args.sizes)
        how += ' --sizes FILE'
    else:
        content = os.path.join(args.onesauce, 'content', 'retrofe', 'collections')
        sizes = {name: measure(os.path.join(content, name, 'roms')) for name, _, _ in systems}
    if args.from_root != DEFAULT_FROM:
        how += ' --from-root ' + args.from_root
    added, skipped = plan(systems, cores, sizes)
    text = recipe(added, skipped, args.from_root, how)
    if args.out == '-':
        sys.stdout.write(text)
    else:
        with open(args.out, 'w', encoding='utf-8', newline='\n') as f:
            f.write(text)
    print(f'{len(added)} systems added, {len(skipped)} not', file=sys.stderr)
    return 0


if __name__ == '__main__':
    sys.exit(main())
