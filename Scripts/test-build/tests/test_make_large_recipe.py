import contextlib, io, os, pathlib, sys, tempfile, unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / 'automation'))
import make_large_recipe as maker

HERE = pathlib.Path(__file__).resolve().parent
# The generator's output for the fake share below, with --no-sizes; RetroFE's
# tests (AutomationTests.cpp) check that it parses. UPDATE_GOLDEN=1 rewrites it.
GOLDEN = HERE / 'large-systems-fake.txt'

# name: (launcher =, list.extensions =, roms: {file: bytes}); None: no settings.conf
SHARE = {
    'Atari 2600': ('lr-stella2014, lr-stella', 'a26,bin', {'a.a26': 300}),
    'Commodore Amiga': ('lr-puae2021, lr-uae4arm, amiberry', 'lha', {'a.lha': 50}),
    'Jukebox': ('%ITEM_COLLECTION_NAME%', 'mp4,mp3', {'a.mp3': 10}),
    'MAME': ('lr-mame2003_plus, lr-fbneo, advmame', 'zip', {'a.zip': 900, 'more/b.zip': 900}),
    'Nintendo 64': ('lr-km_ludicrousn64_xtreme_amped', 'n64, z64,n64', {'a.n64': 700}),
    'Nintendo DS': ('drastic', 'zip, nds', {'a.nds': 400}),
    'OpenBOR': ('openbor7142, openbor6330', 'pak', {'a.pak': 5}),
    'Sega Genesis': ('lr-genesisplusgx, lr-fbneo', 'bin,gen,md', {'a.md': 100}),
    'Sega NAOMI': ('flycast, lr-flycastvl', 'zip,chd', {'a.zip': 200}),
    'Sony PSP': ('ppsspp', 'iso,cso', {'a.iso': 2000}),
    'WoW Action Max': ('hypseus', 'actionmax', {'a.actionmax': 1}),
    'Bally Astrocade': ('lr-mess-astrocde', 'zip', {'a.zip': 20}),
    'No Settings': None,
}
CORES = ['stella2014', 'stella', 'puae2021', 'mame2003_plus', 'fbneo', 'mupen64plus_next', 'melonds',
         'genesis_plus_gx', 'flycast', 'ppsspp']


def make_share(root):
    """A small OneSauce share: settings in appdata, roms in content, and a folder without roms."""
    content = root / 'content' / 'retrofe' / 'collections'
    settings = root / 'appdata' / 'retrofe' / 'collections'
    for name, entry in SHARE.items():
        (content / name / 'roms').mkdir(parents=True)
        if entry is None:
            continue
        launcher, extensions, roms = entry
        (settings / name).mkdir(parents=True)
        (settings / name / 'settings.conf').write_text(
            f'# A comment = no\nlist.path = %BASE_ITEM_PATH%/%ITEM_COLLECTION_NAME%/roms\nlist.extensions = {extensions}\n\nlauncher = {launcher}\n')
        for file, size in roms.items():
            (content / name / 'roms' / file).parent.mkdir(parents=True, exist_ok=True)
            (content / name / 'roms' / file).write_bytes(b'x' * size)
    (content / 'Main').mkdir()   # a menu: no roms folder, not a system
    index = root / 'index.txt'
    index.write_text(''.join(f'2026-12-01 0000000{i} {core}_libretro.dll.zip\n' for i, core in enumerate(CORES)))
    return index


class MakeLargeRecipe(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.share = pathlib.Path(self.temp.name) / 'share'
        self.index = make_share(self.share)
        self.out = pathlib.Path(self.temp.name) / 'large-systems.txt'

    def generate(self, *options):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(maker.main(['--onesauce', str(self.share), '--core-index', str(self.index),
                                         '--out', str(self.out), *options]), 0)
        return self.out.read_text(encoding='utf-8')

    def sections(self, text):
        return [line[len('section '):] for line in text.splitlines() if line.startswith('section ')]

    def test_launchers_map_to_cores_and_downloads(self):
        cores = set(CORES)
        self.assertEqual(maker.choose(['lr-genesisplusgx'], cores), ('core', 'genesis_plus_gx', 'lr-genesisplusgx'))
        self.assertEqual(maker.choose(['lr-km_ludicrousn64_xtreme_amped'], cores)[1], 'mupen64plus_next')
        self.assertEqual(maker.choose(['lr-km_potator'], cores | {'potator'})[1], 'potator')
        self.assertEqual(maker.choose(['lr-fake08', 'lr-retro8'], cores | {'retro8'})[:2], ('core', 'retro8'))
        self.assertEqual(maker.choose(['lr-uae4arm'], cores)[1], 'puae2021')
        self.assertEqual(maker.choose(['drastic'], cores)[:2], ('core', 'melonds'))
        self.assertEqual(maker.choose(['ppsspp'], cores)[:2], ('emulator', ('emulator-ppsspp', 'PPSSPP')))
        self.assertEqual(maker.choose(['flycast'], cores)[:2], ('emulator', ('emulator-flycast', 'Flycast')))
        self.assertEqual(maker.choose(['lr-flycast'], cores)[:2], ('core', 'flycast'), 'lr-flycast is the core')
        # The first that maps wins; those RetroFE can't install are passed over
        self.assertEqual(maker.choose(['advmame', 'lr-advmame', 'lr-fbneo', 'lr-mame2003_plus'], cores)[1], 'fbneo')
        for launchers in (['hypseus'], ['amiberry'], ['advmame'], ['mjolnir', 'lr-mjolnir'], ['openbor7142'],
                          ['%ITEM_COLLECTION_NAME%'], ['lr-mess-astrocde'], []):
            self.assertIsNone(maker.choose(launchers, cores), launchers)

    def test_extensions_as_manage_keeps_them(self):
        self.assertEqual(maker.normalise_extensions('cue, chd'), 'cue,chd')
        self.assertEqual(maker.normalise_extensions('zip, .7z ,ZIP;zip'), 'zip,7z,ZIP')

    def test_no_sizes_keeps_name_order_and_lists_what_is_skipped(self):
        text = self.generate('--no-sizes')
        self.assertTrue(text.startswith('# RetroFE-Large, part 2'))
        self.assertIn('#   make_large_recipe.py --onesauce SHARE --core-index FILE --no-sizes\n', text)
        self.assertNotIn(str(self.share), text, 'no local paths')
        self.assertEqual(self.sections(text), ['Lists', 'Atari 2600', 'Commodore Amiga', 'MAME', 'Nintendo 64', 'Nintendo DS',
                                               'Sega Genesis', 'Sega NAOMI', 'Sony PSP', 'Done'])
        head = text.split('on-error continue')[0]
        self.assertIn('# 8 systems, in name order.\n', head)
        for name, why in [('Bally Astrocade', 'lr-mess-astrocde'), ('Jukebox', 'not a system'), ('No Settings', 'OneSauce: none'),
                          ('OpenBOR', 'own engine'), ('WoW Action Max', 'hypseus')]:
            line = next((line for line in head.splitlines() if line.startswith(f'#   {name}: ')), '')
            self.assertIn(why, line, name)
        self.assertNotIn('Main', head)
        # A system: its core installed unless it is, its launcher captured, the
        # system added at the top level unless it's there, then its games
        start = text.index('section Nintendo 64\n')
        block = text[start:text.index('\n\n', start)]
        self.assertEqual(block.splitlines(), [
            'section Nintendo 64',
            'open download-core core=mupen64plus_next',
            'if download:canInstall yes', '  action download.install', '  wait 900', 'end',
            'expect download:isInstalled yes',
            'capture launcher download:launcher',
            'open system-add',
            'set system:addName Nintendo 64',
            'if-not system:addNameTaken yes',
            '  set system:addLauncher ${launcher}',
            '  set system:addExtensions n64,z64',
            '  set system:addMenu Main',
            '  action system.create',
            '  wait',
            'end',
            'open system-add-games "id=Nintendo 64"',
            'set system:importSubfolders yes',
            'set system:importArtwork yes',
            'set system:importMetadata yes',
            'set system:importFrom \\\\JOHN-DESKTOP\\OneSauce\\content\\retrofe\\collections\\Nintendo 64\\roms',
            'wait 3600',
            'action system.copyGames',
            'wait 21600',
            'expect system:importComplete yes'])
        self.assertIn('section Sony PSP\nopen download-emulator id=emulator-ppsspp\n', text)
        self.assertIn('section Sega NAOMI\nopen download-emulator id=emulator-flycast\n', text)
        self.assertIn('section Nintendo DS\nopen download-core core=melonds\n', text)
        self.assertIn('  set system:addExtensions zip,nds\n', text)

    def test_measured_sizes_put_the_smallest_first(self):
        text = self.generate()
        self.assertEqual(self.sections(text)[1:-1], ['Commodore Amiga', 'Sega Genesis', 'Sega NAOMI', 'Atari 2600', 'Nintendo DS',
                                                     'Nintendo 64', 'MAME', 'Sony PSP'])
        self.assertIn('#   make_large_recipe.py --onesauce SHARE --core-index FILE\n', text)
        self.assertIn("# MAME: core mame2003_plus (OneSauce's lr-mame2003_plus), 0 MB of roms\n", text)
        self.assertIn('# 8 systems, smallest roms folder first, 0 MB of roms in all.\n', text)

    def test_sizes_from_a_file_and_another_root(self):
        sizes = pathlib.Path(self.temp.name) / 'sizes.tsv'
        sizes.write_text('9\t5\t1\tSony PSP\n9\t1\t1\tMAME\n9\t\t0\tJukebox\nnot\ta\tsize\n9\t3\t1\tAtari 2600\n')
        text = self.generate('--sizes', str(sizes), '--from-root', 'D:\\OneSauce\\')
        # Those the file doesn't list count as empty: first, by name
        self.assertEqual(self.sections(text)[1:-1], ['Commodore Amiga', 'Nintendo 64', 'Nintendo DS', 'Sega Genesis', 'Sega NAOMI',
                                                     'MAME', 'Atari 2600', 'Sony PSP'])
        self.assertIn('set system:importFrom D:\\OneSauce\\content\\retrofe\\collections\\MAME\\roms\n', text)
        self.assertIn('--sizes FILE --from-root D:\\OneSauce\\', text)

    def test_the_golden_output_for_the_fake_share(self):
        text = self.generate('--no-sizes')
        if os.environ.get('UPDATE_GOLDEN'):
            GOLDEN.write_text(text, encoding='utf-8', newline='\n')
        self.assertEqual(text, GOLDEN.read_text(encoding='utf-8'), 'run with UPDATE_GOLDEN=1 to write ' + GOLDEN.name)

    def test_the_committed_recipe_was_generated(self):
        recipe = pathlib.Path(maker.DEFAULT_OUT)
        text = recipe.read_text(encoding='utf-8')
        self.assertIn('# Generated by Scripts/test-build/automation/make_large_recipe.py', text)
        self.assertIn('#   make_large_recipe.py --onesauce SHARE --core-index FILE', text)
        self.assertNotIn('/mnt/', text)
        self.assertEqual(text.count('section '), text.count('\nsection '), 'sections start lines')


if __name__ == '__main__':
    unittest.main()
