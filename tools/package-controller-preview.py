"""Package downloaded CI artifacts without game data or local configuration."""
import argparse
import hashlib
import json
import shutil
import subprocess
import tarfile
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VERSION = 'v0.1.0-alpha.2-build60'


def one(directory, name):
    matches = list(directory.rglob(name))
    assert len(matches) == 1, (name, matches)
    return matches[0]


def instructions(russian):
    if russian:
        return '''# Установка Controller Preview — build60

Это модифицированная тестовая версия Fallout 2 CE, без игровых данных.
Сделайте копии своей игры, конфигурации и сохранений. Используйте отдельную
папку для теста и отдельные папки для разных игр/модов.

- Linux/Deck: положите fallout2-ce рядом со своими master.dat, critter.dat,
  data/ и fallout2.cfg. Выполните chmod +x fallout2-ce. В Steam добавьте его
  сторонней игрой с этой рабочей папкой, без Proton. Нужны SDL2 и zlib.
- Windows x64: положите fallout2-ce.exe в свою папку игры и запустите.
  При отсутствии MSVCP140/VCRUNTIME140 установите Microsoft Visual C++ x64 Runtime:
  https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist
- Mac: положите fallout2-ce.app в свою папку с игровыми данными и запустите.
  Приложение universal (Intel/Apple Silicon), без подписи/нотаризации.
  Если macOS блокирует запуск, сначала проверьте источник и контрольную сумму;
  разрешение запуска конкретного приложения доступно в настройках безопасности.

Конфиг игры не заменяйте. Исправьте в нём старые Windows-пути к DAT и патчам,
если переносите игру на Linux/Mac. Для стандартного расположения подходят
master_dat=master.dat, critter_dat=critter.dat, master_patches=data,
critter_patches=data в разделе [system]. У мода могут быть свои пути — сохраняйте их.

Deck: если SDL видит только неработающий виртуальный контроллер, отключите
Steam Input для ярлыка. Трекпады должны отправлять мышь/клики, без дублирования
кнопок геймпада клавиатурой. На обычном геймпаде могут отсутствовать задние кнопки.

Справка: F1, View в главном меню, либо L5 > Управление / Язык вне боя.
Y / L / кнопка EN/RU в справке: AUTO, ENGLISH, RUSSIAN. Выбор сохраняется
в fallout2.cfg: [controller] ui_language=auto|english|russian.
Это язык наших дополнений. Самой игре нужны файлы её локализации; русским
подписям нужны шрифты с кириллицей. Инструкция controls.ru.md описывает все режимы.

BUILD.json содержит точный коммит, ссылку CI и SHA256 бинарника. SHA256SUMS
на странице выпуска проверяет архив целиком. Компиляция и автотесты не заменяют
игровую проверку. Эта версия ещё не прошла полный ручной тест build60.

Графика фильтра сгенерирована для проекта; исходники и происхождение есть в архиве исходников.
Старая Git-история разработки содержит прежние референсы — см. NOTICE.md.
'''
    return '''# Install Controller Preview — build60

This is a modified testing version of Fallout 2 CE, without game data.
Back up your game, configuration and saves. Use a separate test folder and
separate directories for each game/mod.

- Linux/Deck: place fallout2-ce alongside your own master.dat, critter.dat,
  data/ and fallout2.cfg. Run chmod +x fallout2-ce. Add it as a native non-Steam
  game with this working directory; do not enable Proton. SDL2 and zlib are required.
- Windows x64: put fallout2-ce.exe in your game directory and launch it.
  Missing MSVCP140/VCRUNTIME140? Install the Microsoft Visual C++ x64 Runtime:
  https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist
- Mac: put fallout2-ce.app in your game-data directory and launch it.
  The universal Intel/Apple Silicon app is unsigned and not notarized. If macOS
  blocks it, verify the source and checksum before allowing this specific app
  through system security settings.

Keep your own game configuration. Fix old Windows paths when moving to Linux/Mac.
For a standard layout, [system] can use master_dat=master.dat,
critter_dat=critter.dat, master_patches=data, critter_patches=data.
Mods may have custom paths; preserve those rather than replacing the config.

Deck: if SDL only sees an unresponsive virtual pad, disable Steam Input for this
shortcut. Trackpads should send mouse and clicks; avoid duplicating native pad
buttons with extra keyboard mappings. Ordinary pads may lack rear buttons.

Help: F1, View in the main menu, or L5 > Controls / Language outside combat.
Y / L / the EN/RU button cycles AUTO, ENGLISH, RUSSIAN. This persists in
fallout2.cfg: [controller] ui_language=auto|english|russian.
This changes our added UI only. The game needs its own localization data;
Russian labels need Cyrillic game fonts. See controls.en.md for every context.

BUILD.json records the exact source commit, CI URL and executable SHA256.
SHA256SUMS on the release page verifies each entire archive. Compilation and
automated tests do not replace gameplay testing. Build60 still needs manual QA.

The inventory artwork was generated for this project; sources and provenance are in the source archive.
The development Git history still includes earlier reference assets; see NOTICE.md.
'''


def package(artifacts, output, commit, run_url):
    output.mkdir(parents=True, exist_ok=True)
    archives = []
    for platform, name in [('linux-x86_64', 'fallout2-ce'),
                           ('windows-x64', 'fallout2-ce.exe'),
                           ('macos-universal', 'fallout2-ce-macos.zip')]:
        artifact = artifacts / ('fallout2-controller-preview-' + platform)
        if not artifact.is_dir():
            continue
        binary = one(artifact, name)
        assert binary.stat().st_size > 100000, binary
        if platform.startswith('linux'):
            assert binary.read_bytes()[:4] == b'\x7fELF'
        if platform.startswith('windows'):
            assert binary.read_bytes()[:2] == b'MZ'
        with tempfile.TemporaryDirectory(prefix='controller-preview-') as temporary:
            folder = Path(temporary) / ('fallout2-controller-preview-' + VERSION + '-' + platform)
            folder.mkdir()
            for file in ('LICENSE.md', 'NOTICE.md', 'CHANGELOG.md'):
                shutil.copy2(ROOT / file, folder / file)
            for language in ('en', 'ru'):
                shutil.copy2(ROOT / f'docs/controls.{language}.md', folder)
                (folder / f'INSTALL.{language}.md').write_bytes(instructions(language == 'ru').encode())
            (folder / 'controller-ui.example.ini').write_bytes(
                b'; Merge this section into your existing fallout2.cfg; do not replace it.\n'
                b'[controller]\nui_language=auto\n')
            shutil.copytree(one(artifact, 'notices'), folder / 'THIRD_PARTY_NOTICES')
            metadata = {'version': VERSION, 'build': 60, 'platform': platform,
                        'commit': commit, 'workflow': run_url,
                        'executable_artifact_sha256': hashlib.sha256(binary.read_bytes()).hexdigest(),
                        'game_data_included': False, 'manual_build60_qa': 'pending',
                        'publication': 'preview with project-generated inventory artwork; see NOTICE.md for source-history provenance'}
            (folder / 'BUILD.json').write_bytes((json.dumps(metadata, indent=2) + '\n').encode())
            if not platform.startswith('macos'):
                shutil.copy2(binary, folder / name)
            if platform.startswith('linux'):
                archive = output / (folder.name + '.tar.gz')
                def mode(info):
                    info.mode = 0o755 if info.isdir() or info.name.endswith('/fallout2-ce') else 0o644
                    return info
                with tarfile.open(archive, 'w:gz') as tar:
                    tar.add(folder, arcname=folder.name, filter=mode)
            else:
                archive = output / (folder.name + '.zip')
                with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as target:
                    for file in sorted(folder.rglob('*')):
                        if file.is_file():
                            target.write(file, (Path(folder.name) / file.relative_to(folder)).as_posix())
                    if platform.startswith('macos'):
                        # Preserve bundle permissions, resource forks and any symlink entries.
                        with zipfile.ZipFile(binary) as app:
                            for info in app.infolist():
                                assert not Path(info.filename).is_absolute() and '..' not in Path(info.filename).parts
                                data = app.read(info)
                                info.filename = folder.name + '/' + info.filename
                                target.writestr(info, data)
            archives.append(archive)
    assert archives, 'No matching downloaded artifacts'
    # Export only the reviewed current tree, without old commits or .git data.
    source_name = 'fallout2-controller-preview-' + VERSION + '-source'
    source_archive = output / (source_name + '.zip')
    subprocess.run(['git', 'archive', '--format=zip', '--prefix=' + source_name + '/',
                    '--output=' + str(source_archive.resolve()), commit], cwd=ROOT, check=True)
    source_metadata = {'version': VERSION, 'build': 60, 'commit': commit,
                       'git_history_included': False, 'game_data_included': False,
                       'artwork': 'project-generated; source prompts and hashes included'}
    with zipfile.ZipFile(source_archive, 'a', compression=zipfile.ZIP_DEFLATED) as archive:
        archive.writestr(source_name + '/SOURCE.json', json.dumps(source_metadata, indent=2) + '\n')
    archives.append(source_archive)
    checksums = ''.join(hashlib.sha256(path.read_bytes()).hexdigest() + '  ' + path.name + '\n' for path in archives)
    (output / 'SHA256SUMS').write_bytes(checksums.encode())
    print(checksums, end='')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--artifacts', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--commit', required=True)
    parser.add_argument('--run-url', required=True)
    args = parser.parse_args()
    assert len(args.commit) == 40 and all(c in '0123456789abcdef' for c in args.commit)
    package(args.artifacts, args.output, args.commit, args.run_url)
