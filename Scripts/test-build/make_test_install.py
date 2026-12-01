# Stage a fixture and create a test install. See README.md.
import argparse, datetime, errno, os, posixpath, re, shutil, sys, time
# The scripts run with python -I, which leaves this folder off sys.path
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from testdrive import Local, Smb, prepare_build, deploy_build, check_dlls

ONESAUCE = '/mnt/remotes/JOHN-DESKTOP_OneSauce'
FIXTURES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fixtures')
RETRY_DELAY = 15
RETRY_TRIES = 20


def valid_path(path):
    parts = path.rstrip('/').split('/')
    return (bool(path) and not path.startswith('/') and '\\' not in path
            and not any(ord(c) < 32 or c in ':*?<>|"' for c in path)
            and all(p not in ('', '.', '..') and not p.endswith(('.', ' '))
                    and not re.fullmatch(r'(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\..*)?', p, re.IGNORECASE)
                    for p in parts))


class Manifest(list):
    def __init__(self):
        super().__init__()
        self.target = 'fixtures'
        self.root = None
        self.settings = []


def manifest(path):
    entries, targets = Manifest(), set()
    directives = set()
    section, prefix = 'collections', ''
    target_lines = {}
    with open(path, encoding='utf-8-sig') as f:
        for number, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith('#'): continue
            if line.startswith('@'):
                directive, _, value = line.partition(' ')
                value = value.strip()
                if directive in ('@target', '@root'):
                    if directive in directives:
                        raise ValueError(f'line {number}: duplicate {directive}')
                    directives.add(directive)
                    if directive == '@target':
                        if value != 'install': raise ValueError(f'line {number}: invalid target')
                        entries.target = value
                    else:
                        if not valid_path(value) or value.endswith('/'):
                            raise ValueError(f'line {number}: invalid root')
                        entries.root = value
                elif directive == '@set':
                    match = re.fullmatch(r'(\S+)\s+([^=\s#]+)\s*=\s*(.*)', value)
                    if not match or not valid_path(match[1]) or match[1].endswith('/'):
                        raise ValueError(f'line {number}: invalid setting')
                    entries.settings.append((match[1], match[2], match[3], number))
                else:
                    raise ValueError(f'line {number}: invalid directive')
                continue
            if line.startswith('[') and line.endswith(']'):
                parts = line[1:-1].split('=>')
                section = parts[0].strip()
                prefix = parts[1].strip() if len(parts) == 2 else ''
                if len(parts) > 2 or section not in ('collections', 'appdata', 'base_assets') or (prefix and (not valid_path(prefix) or not prefix.endswith('/'))):
                    raise ValueError(f'line {number}: invalid section')
                continue
            optional = line.endswith(' ?')
            if optional: line = line[:-2].rstrip()
            parts = line.split('=>')
            if len(parts) > 2: raise ValueError(f'line {number}: invalid mapping')
            source = parts[0].strip()
            target = parts[1].strip() if len(parts) == 2 else source
            if not valid_path(source) or not valid_path(target):
                raise ValueError(f'line {number}: invalid path')
            if source.endswith('/') != target.endswith('/'):
                raise ValueError(f'line {number}: source and target must both be files or folders')
            target = prefix + target
            key = target.rstrip('/').casefold()
            if key in targets: raise ValueError(f'line {number}: duplicate target {target}')
            for _, old_source, old_target, _ in entries:
                old_key = old_target.rstrip('/').casefold()
                if (old_target.endswith('/') and key.startswith(old_key + '/')) or (target.endswith('/') and old_key.startswith(key + '/')):
                    raise ValueError(f'line {number}: overlapping folder target {target}')
            target_lines[key] = number
            targets.add(key)
            entries.append((section, source, target, optional))
    for file, key, value, number in entries.settings:
        if not any(file.casefold() == target.rstrip('/').casefold() or
                   target.endswith('/') and file.casefold().startswith(target.casefold())
                   for _, _, target, _ in entries):
            raise ValueError(f'line {number}: setting file is not staged: {file}')
    if entries.target == 'install':
        build_folder = ((entries.root + '/') if entries.root else '') + 'retrofe'
        for _, _, target, _ in entries:
            key = target.rstrip('/').casefold()
            build = build_folder.casefold()
            if key == build or key.startswith(build + '/'):
                raise ValueError(f'line {target_lines[key]}: target overlaps build folder: {target}')
    return entries


def inspect_sources(sources, entries, dry_run=False):
    available, missing, total_files, total_size = [], [], 0, 0
    for section, src, target, optional in entries:
        path = os.path.join(sources[section], src)
        exists = os.path.isdir(path) if src.endswith('/') else os.path.isfile(path)
        if not exists:
            message = f'{section}: {src}'
            if optional: print(f'Not in OneSauce: {message}')
            else: missing.append(message)
            continue
        available.append((section, src, target, optional))
        if dry_run:
            files = [os.path.join(root, name) for root, _, names in os.walk(path) for name in names] if src.endswith('/') else [path]
            size = sum(os.path.getsize(file) for file in files)
            total_files += len(files)
            total_size += size
            print(f'{section}: {src} => {target}: {len(files)} files, {size} bytes')
    if dry_run: print(f'Total: {total_files} files, {total_size} bytes')
    if missing: raise ValueError('Missing sources:\n' + '\n'.join(missing))
    return available


class SizeMismatch(OSError):
    pass


def copy_file(drive, src, dest):
    for attempt in range(1, RETRY_TRIES + 1):
        step = 'open'
        try:
            # The CIFS mount refuses large files written with read/write loops;
            # kernel copies work on that drive.
            if isinstance(drive, Local):
                step = 'copy'
                shutil.copyfile(src, dest)
            else:
                with open(src, 'rb') as inp, drive.open(dest, 'wb') as out:
                    step = 'write'
                    shutil.copyfileobj(inp, out)
                    step = 'flush'
                    out.flush()
                    step = 'close'
            step = 'size check'
            if drive.getsize(dest) != os.path.getsize(src):
                raise SizeMismatch(errno.EIO, 'Copied file size differs from source', dest)
            return
        except OSError as e:
            if attempt == RETRY_TRIES or not isinstance(e, SizeMismatch) and e.errno not in (errno.EAGAIN, errno.EBUSY):
                raise
            print(f'Busy at {step}, copying again in {RETRY_DELAY} s (try {attempt + 1} of {RETRY_TRIES}): {dest}')
            time.sleep(RETRY_DELAY)


def stage(drive, name, sources, entries, destination=None):
    destination = destination or posixpath.join('fixtures', name)
    copied = skipped = size = 0
    for section, src, target, _ in entries:
        srcpath = os.path.join(sources[section], src)
        files = []
        if src.endswith('/'):
            drive.makedirs(drive.join(destination, target))
            for root, dirs, names in os.walk(srcpath):
                for directory in dirs:
                    relative = os.path.relpath(os.path.join(root, directory), srcpath).replace(os.sep, '/')
                    drive.makedirs(drive.join(destination, posixpath.join(target, relative)))
                dirs.sort()
                for file in sorted(names):
                    path = os.path.join(root, file)
                    files.append((path, posixpath.join(target, os.path.relpath(path, srcpath).replace(os.sep, '/'))))
        else:
            files.append((srcpath, target))
        for path, dest in files:
            dest = drive.join(destination, dest)
            length = os.path.getsize(path)
            if drive.exists(dest) and drive.getsize(dest) == length:
                skipped += 1
                continue
            drive.makedirs(drive.dirname(dest))
            copy_file(drive, path, dest)
            copied += 1
            size += length
    print(f'Copied {copied}, skipped {skipped} files ({size / 1000000:.2f} MB copied)')


def apply_settings(drive, destination, settings):
    for file, key, value, number in settings:
        path = drive.join(destination, file)
        with drive.open(path, 'rb') as f:
            data = f.read()
        bom = data.startswith(b'\xef\xbb\xbf')
        text = data.decode('utf-8-sig')
        newline = '\r\n' if '\r\n' in text else '\n'
        lines = text.splitlines(keepends=True)
        pattern = re.compile(r'^\s*' + re.escape(key) + r'\s*=')
        found = False
        for i, line in enumerate(lines):
            if pattern.match(line):
                ending = '\r\n' if line.endswith('\r\n') else '\n' if line.endswith('\n') else ''
                if found:
                    lines[i] = '# ' + line
                else:
                    lines[i] = f'{key} = {value}' + ending
                    found = True
        if not found:
            if lines and not lines[-1].endswith(('\n', '\r')): lines[-1] += newline
            lines.append(f'{key} = {value}' + newline)
        result = ''.join(lines).encode('utf-8')
        with drive.open(path, 'wb') as f:
            f.write((b'\xef\xbb\xbf' if bom else b'') + result)
        print(f'{file}: {key} = {value}')


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--fixtures', required=True)
    parser.add_argument('--install')
    parser.add_argument('--reset', action='store_true')
    parser.add_argument('--onesauce', default=ONESAUCE)
    parser.add_argument('--source')
    parser.add_argument('--appdata')
    parser.add_argument('--base-assets')
    parser.add_argument('--dry-run', action='store_true')
    parser.add_argument('--path', help='the drive as a mounted folder; else SMB')
    parser.add_argument('--pc', default='JOHN-DESKTOP')
    parser.add_argument('--host', default='192.168.1.21')
    parser.add_argument('--share', default='retrofe')
    parser.add_argument('--credentials', default='~/.config/coinops/smb.txt')
    args = parser.parse_args()
    try:
        if not valid_path(args.fixtures) or '/' in args.fixtures: raise ValueError('Invalid fixture name')
        install = args.install or 'RetroFE-' + args.fixtures[0].upper() + args.fixtures[1:]
        if not args.install and install.casefold() == 'retrofe-bare': raise ValueError('RetroFE-Bare requires an explicit --install')
        if not valid_path(install) or '/' in install or install.casefold() in ('builds', 'fixtures', 'backups'): raise ValueError('Invalid install name')
        sources = {'collections': args.source or os.path.join(args.onesauce, 'content/retrofe/collections'),
                   'appdata': args.appdata or os.path.join(args.onesauce, 'appdata/retrofe'),
                   'base_assets': args.base_assets or os.path.join(args.onesauce, 'base_assets')}
        entries = manifest(os.path.join(FIXTURES, args.fixtures + '.txt'))
        if args.dry_run:
            inspect_sources(sources, entries, True)
            return 0
        if args.path:
            if not os.path.isdir(args.path): raise ValueError('--path must be an existing folder')
            root = os.path.normcase(os.path.realpath(args.path))
            for section, folder in sources.items():
                source = os.path.normcase(os.path.realpath(folder))
                try:
                    common = os.path.commonpath([source, root])
                except ValueError:  # Different drives on Windows
                    common = None
                if common in (source, root):
                    raise ValueError(f'--path and {section} source must not overlap')
        spec = entries
        entries = inspect_sources(sources, entries)
        if spec.target == 'install':
            build_folder = ((spec.root + '/') if spec.root else '') + 'retrofe'
            for section, src, target, _ in entries:
                if src.endswith('/') and build_folder.casefold().startswith(target.casefold()):
                    relative = build_folder[len(target):]
                    if os.path.exists(os.path.join(sources[section], src, relative)):
                        raise ValueError(f'target overlaps build folder: {target}{relative}')
        drive = Local(args.path) if args.path else Smb(args.host, args.share, args.credentials)
        if spec.target == 'fixtures':
            stage(drive, args.fixtures, sources, entries)
            apply_settings(drive, posixpath.join('fixtures', args.fixtures), spec.settings)
        path = drive.join(install)
        if drive.exists(path) and not args.reset:
            print(f'{install}: already exists; left as it is')
        else:
            check_dlls()
            build = prepare_build(drive)
            backup = None
            if drive.exists(path):
                drive.makedirs(drive.join('backups'))
                backup = drive.join('backups', install + '-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
                if drive.exists(backup) or drive.exists(backup + '-failed'): raise ValueError(f'Backup already exists: {backup}')
                drive.rename(path, backup)
                print(f'{install}: moved to {backup}')
            try:
                deployed = deploy_build(drive, install, build, spec.root) if spec.root else deploy_build(drive, install, build)
                if not deployed: raise OSError('deployment failed')
            except (OSError, SystemExit) as e:
                if backup:
                    failed = backup + '-failed'
                    if drive.exists(path): drive.rename(path, failed)
                    drive.rename(backup, path)
                    print(f'{install}: restored from {backup}; partial install saved as {failed}', file=sys.stderr)
                print(f'{install}: not updated ({e})', file=sys.stderr)
                return 1
        if spec.root:
            from testdrive import write
            write(drive, drive.join(install, 'retrofe-root.txt'), (spec.root + '\n').encode('utf-8'))
        if spec.target == 'install':
            stage(drive, args.fixtures, sources, entries, install)
            apply_settings(drive, install, spec.settings)
            return 0
        systems = sorted({(target.split('/roms/', 1)[0] if '/roms/' in target else target.rstrip('/')[:-5]) for _, _, target, _ in entries if '/roms/' in target or target.rstrip('/').endswith('/roms')})
        print('Manage > Add games > From:')
        for system in systems:
            print('\\\\' + args.pc + '\\' + args.share + '\\fixtures\\' + args.fixtures + '\\' + system.replace('/', '\\') + '\\roms')
        return 0
    except (ValueError, OSError) as e:
        print(e, file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
