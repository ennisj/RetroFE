# Restore selected test installs from the deployed base. See README.md.
import argparse, os, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from testdrive import Local, Smb
from make_test_install import valid_path


def reset(drive, name, dry_run=False):
    if not name.startswith('RetroFE-') or not valid_path(name) or '/' in name:
        raise ValueError('Invalid install name: ' + name)
    base, target = drive.join('base'), drive.join(name)
    if isinstance(drive, Local):
        root = os.path.realpath(drive.root)
        for path in (base, target):
            if os.path.commonpath((root, os.path.realpath(path))) != root or os.path.islink(path):
                raise ValueError('Path outside drive root')
    if not drive.isdir(base) or not drive.exists(drive.join('base', 'retrofe', 'retrofe.exe')):
        raise ValueError('Missing base install')
    if not drive.isdir(target): raise ValueError('Install folder does not exist')
    if drive.exists(drive.join(name, 'retrofe-root.txt')): raise ValueError('Install has retrofe-root.txt')

    def mirror(relative=''):
        src = drive.join('base', relative)
        dst = drive.join(name, relative)
        source = set(drive.listdir(src))
        existing = set(drive.listdir(dst)) if drive.isdir(dst) else set()
        for entry in sorted(existing - source):
            path = drive.join(name, relative, entry)
            print('Delete ' + path)
            if not dry_run:
                if drive.isdir(path) and not (isinstance(drive, Local) and os.path.islink(path)): drive.rmtree(path)
                else: drive.remove(path)
        for entry in sorted(source):
            rel = '/'.join(filter(None, (relative, entry)))
            a, b = drive.join('base', rel), drive.join(name, rel)
            if isinstance(drive, Local) and os.path.islink(a): raise ValueError('Symlink in base: ' + a)
            if entry in existing and isinstance(drive, Local) and os.path.islink(b):
                print('Delete ' + b)
                if not dry_run: drive.remove(b)
                existing.remove(entry)
            if entry in existing and drive.isdir(a) != drive.isdir(b):
                print('Delete ' + b)
                if not dry_run:
                    if drive.isdir(b): drive.rmtree(b)
                    else: drive.remove(b)
                existing.remove(entry)
            if drive.isdir(a):
                if not dry_run: drive.makedirs(b)
                mirror(rel)
            else:
                # Every file, even one of the same size: a build can change a
                # layout file or DLL without changing its size
                print('Copy ' + a + ' -> ' + b)
                if not dry_run:
                    drive.makedirs(drive.dirname(b))
                    if isinstance(drive, Local):
                        # The PC's CIFS mount truncates large files written with
                        # read/write loops; kernel copies work (README.md)
                        shutil.copyfile(a, b)
                    else:
                        with drive.open(a, 'rb') as inp, drive.open(b, 'wb') as out: shutil.copyfileobj(inp, out)
                    if drive.getsize(a) != drive.getsize(b):
                        raise OSError('Copied file size differs: ' + b)
    mirror()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--install', action='append', required=True)
    parser.add_argument('--dry-run', action='store_true')
    parser.add_argument('--path')
    parser.add_argument('--host', default='192.168.1.21')
    parser.add_argument('--share', default='retrofe')
    parser.add_argument('--credentials', default='~/.config/coinops/smb.txt')
    args = parser.parse_args()
    if args.path and not os.path.isdir(args.path):
        print('--path must be an existing folder', file=sys.stderr); return 1
    drive = Local(args.path) if args.path else Smb(args.host, args.share, args.credentials)
    failed = False
    for name in args.install:
        try: reset(drive, name, args.dry_run)
        except (OSError, ValueError) as e:
            print(f'{name}: reset failed ({e}). Is RetroFE running? Close it and retry.', file=sys.stderr)
            failed = True
    return int(failed)

if __name__ == '__main__': sys.exit(main())
