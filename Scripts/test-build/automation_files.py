# Generate the double-click scripts and synchronize their recipes.
import os
from testdrive import write

RECIPES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'automation')
# Where RetroFE writes each recipe's report: <root>\automation\<recipe stem>-report.txt
REPORTS = 'automation'


def batch(name, recipes=(), reset=True, confirm=False):
    name = name.replace('%', '%%')
    install = '%~dp0..\\' + name
    base = r'%~dp0..\base'
    lines = ['@echo off', 'setlocal DisableDelayedExpansion']
    if confirm:
        lines += ['echo Everything in RetroFE-Large, including copied games, will be deleted.',
                  'choice /M "Continue"', 'if errorlevel 2 goto failed']
    lines += [f'if not exist "{install}\\" (echo Install folder is missing. & goto failed)']
    if reset:
        lines += [f'if not exist "{base}\\retrofe\\retrofe.exe" (echo Base install is missing. & goto failed)',
                  'tasklist /FI "IMAGENAME eq retrofe.exe" /NH | find /I "retrofe.exe" >nul',
                  'if not errorlevel 1 (echo RetroFE is running. Close it first. & goto failed)',
                  f'robocopy "{base}" "{install}" /MIR /R:1 /W:1 /NFL /NDL /NJH /NJS /NP',
                  'if errorlevel 8 goto failed']
    if recipes:
        args = ' '.join(f'--automate "%~dp0{r.replace("%", "%%")}"' for r in recipes)
        lines += [f'start "" /wait "{install}\\retrofe\\retrofe.exe" {args}',
                  'if %errorlevel% neq 0 goto failed', f'echo Reports: "{install}\\{REPORTS}"']
    lines += ['echo OK', 'pause', 'exit /b 0', ':failed', 'echo FAILED', 'pause', 'exit /b 1']
    return ('\r\n'.join(lines) + '\r\n').encode('ascii')


def sync(drive, installs):
    files = {}
    for name in sorted(os.listdir(RECIPES)):
        # ci-*.txt recipes are for Windows CI's stand-in install, not the PC
        if (name.endswith('.txt') and not name.startswith('ci-')) or name == 'README.md':
            with open(os.path.join(RECIPES, name), 'rb') as f: files[name] = f.read()
    large = ['starter.txt'] + sorted(n for n in files if n.startswith('large-') and n.endswith('.txt'))
    for name in installs:
        if not drive.isdir(drive.join(name)) or drive.exists(drive.join(name, 'retrofe-root.txt')): continue
        files[f'Reset {name}.bat'] = batch(name)
        if name == 'RetroFE-Starter': files['Set up RetroFE-Starter.bat'] = batch(name, ['starter.txt'])
        if name == 'RetroFE-Large':
            files['Set up RetroFE-Large.bat'] = batch(name, large, confirm=True)
            files['Continue RetroFE-Large.bat'] = batch(name, large, reset=False)
    folder = drive.join('automation')
    drive.makedirs(folder)
    for name in drive.listdir(folder):
        if (name.lower().endswith(('.txt', '.bat')) or name.lower() == 'readme.md') and name not in files:
            path = drive.join('automation', name)
            if drive.isdir(path): drive.rmtree(path)
            else: drive.remove(path)
    for name, data in files.items(): write(drive, drive.join('automation', name), data)
