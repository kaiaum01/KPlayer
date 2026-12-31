"""Build the standalone Windows edition from the same source as the R36S."""
from argparse import ArgumentParser
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[1]
WINDOWS = ROOT / 'windows'
ART = ROOT / 'ports/kplayer'
NAME = 'KPlayer-Global-1.0.0-Windows-x64'
SDL = 'b37740a72a7a9706216df9f0134894bb7a850b356fd149398c67d874cbcfacb4'
VLC = '992d19dbd0b8a7cde9167d2f7780b1ef6f92acc8a71acfa736101a21f35181e1'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def compile_app(zig, build, exe):
    # POSIX-only APIs are disabled or replaced in desktop.h.
    for header in ('dlfcn.h glob.h netdb.h spawn.h sys/socket.h sys/statvfs.h '
                   'sys/resource.h sys/wait.h linux/fb.h linux/input.h poll.h '
                   'sys/ioctl.h sys/mman.h sys/un.h').split():
        target = build / 'include' / header
        target.parent.mkdir(exist_ok=True, parents=True)
        target.touch()
    spectrum = build / 'spectrum.o'
    subprocess.run([zig, 'cc', '-target', 'x86_64-windows-gnu', '-O2', '-g0', '-c',
                    WINDOWS / 'spectrum.c', '-o', spectrum], check=True)
    subprocess.run([
        zig, 'cc', '-target', 'x86_64-windows-gnu', '-std=gnu11', '-DSDL_MAIN_HANDLED',
        '-I', build / 'include', '-I', ROOT / 'source/include',
        '-include', WINDOWS / 'desktop.h', ROOT / 'source/kplayer.c',
        WINDOWS / 'app.manifest', spectrum, '-O1', '-g0', '-Wl,--stack,33554432', '-Wl,--subsystem,windows',
        '-lws2_32', '-lshell32', '-lcomdlg32', '-lole32', '-luuid', '-o', exe
    ], check=True)


def resources(app, sdl, vlc):
    if sha(sdl) != SDL or sha(vlc) != VLC:
        raise ValueError('Unexpected SDL2 or VLC package checksum')
    shutil.copyfile(sdl, app / 'SDL2.dll')
    with zipfile.ZipFile(vlc) as z:
        for member in z.namelist():
            rel = member.removeprefix('vlc-3.0.23/')
            if not (rel.startswith('plugins/') or rel in (
                    'libvlc.dll', 'libvlccore.dll', 'AUTHORS.txt', 'COPYING.txt')):
                continue
            if member.endswith('/'):
                continue
            dest = (app / rel).resolve()
            if not dest.is_relative_to(app.resolve()):
                raise ValueError(rel)
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(z.read(member))
    for name in ['fonts/Interface.ttf', 'fonts/Bold.ttf', 'cover.png', 'youtube-banner.png',
                 'saimo-br.m3u', 'podcast_catalog.json', 'sprites/botoes.png',
                 'sprites/categorias.png', 'sprites/controles.png']:
        (app / name).parent.mkdir(exist_ok=True)
        shutil.copyfile(ART / name, app / name)
    for pattern in ['sprites/weather-*.jpg', 'sprites/banner-*.jpg', 'licencas/*.txt']:
        for item in ART.glob(pattern):
            (app / item.parent.name).mkdir(exist_ok=True)
            shutil.copyfile(item, app / item.parent.name / item.name)
    shutil.copyfile(ROOT / 'public/assets/previews/cinema_still.jpg', app / 'sprites/banner.jpg')
    for name in ('LICENSE', 'TERMS.md'):
        shutil.copyfile(ROOT / name, app / name)
    shutil.copyfile(WINDOWS / 'README.md', app / 'LEIA-ME.md')


def main():
    parser = ArgumentParser()
    parser.add_argument('--zig', default='zig')
    parser.add_argument('--sdl', type=Path, required=True)
    parser.add_argument('--vlc', type=Path, required=True)
    parser.add_argument('--out', type=Path, default=ROOT / 'build')
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    archive = args.out / (NAME + '.zip')
    with TemporaryDirectory(dir=args.out) as tmp:
        build = Path(tmp).resolve()
        app = build / 'KPlayer-Windows'
        app.mkdir()
        exe = build / 'KPlayer.exe'
        compile_app(args.zig, build, exe)
        resources(app, args.sdl, args.vlc)
        shutil.copyfile(exe, app / 'KPlayer.exe')
        with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=3) as z:
            for p in sorted(app.rglob('*')):
                if p.is_file():
                    z.write(p, p.relative_to(build))
            for folder in ['Musicas', 'Videos']:
                z.writestr('KPlayer-Windows/midias/' + folder + '/', b'')
    with zipfile.ZipFile(archive) as z:
        if z.testzip() is not None:
            raise ValueError('ZIP integrity error')
    archive.with_suffix('.zip.sha256').write_text(sha(archive) + '  ' + archive.name + '\n',
                                                 encoding='ascii')
    print(archive)


if __name__ == '__main__':
    main()
