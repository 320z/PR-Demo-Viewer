# Builds PR Demo Viewer's packages in app/out: the folder a player would extract, its zip and the
# installer. Build the engine first (build_engine.cmd). Needs Python 3.8 or newer, the .NET SDK and Inno Setup 7.
#
#   python build_app.py [--inno <ISCC.exe>] [--compare <game folder>]...
#
# The package carries this repository's own builds and their licences, and no file of Project Reality
# or Battlefield 2: with --compare, every file is compared with that installation's and a match stops it.
import argparse
import glob
import hashlib
import os
import re
import shutil
import subprocess
import sys
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
ENGINE = os.path.join(REPO, "out", "build", "viewer-x86", "bin_client")
EXTERNAL = os.path.join(REPO, "Code", "BF2", "External")
NAME = "PR Demo Viewer"
OUT = os.path.join(HERE, "out")
TARGET = os.path.join(OUT, NAME)

ENGINE_FILES = ["BF2.exe", "RendDX9.dll", "SwiffPlayer.dll", "BF2Audio.dll",
                "TextureAtlasBuilder.dll", "BF2VoipServer.dll", "dice_py.dll"]
LICENCES = {
    "OpenBF2-GPLv3.txt": REPO + "/LICENSE",
    "Python.txt": EXTERNAL + "/python-embedded/py-src-2.3.4/LICENSE",
    "Ogg.txt": EXTERNAL + "/libogg-1.3.6/COPYING",
    "Vorbis.txt": EXTERNAL + "/libvorbis-1.3.7/COPYING",
}
# These keep their notice in the comment that opens a source file.
NOTICES = {
    "zlib.txt": EXTERNAL + "/zlib-1.2.3/zlib.h",
    "Minizip.txt": EXTERNAL + "/zlib-1.2.3/contrib/minizip/unzip.h",
    "TinyXML.txt": EXTERNAL + "/TinyXML/tinyxml.h",
    "RSA-MD5.txt": EXTERNAL + "/GameSpy/md5c.c",
    "GameSpy.txt": EXTERNAL + "/GameSpy/gcdkey/gcdkeys.h",
    "gameswf.txt": EXTERNAL + "/gameswf/gameswf.h",
    "gameswf-base.txt": EXTERNAL + "/base/tu_random.cpp",
}
README = """PR DEMO VIEWER
Created by samu (https://github.com/samussd)


ENGLISH
Watch the Project Reality demos you have already recorded.

1. Run the installer, or extract the whole zip to a folder of yours.
2. Open PR Demo Viewer (PRDemoViewer.exe).
3. Pick a demo and click Watch.

Project Reality must be installed. This program only reads the installation and your PR profile; it never changes them.
What it writes goes to %LOCALAPPDATA%\\PRDemoViewer. To remove everything, use Settings > Uninstall.
When it opens it asks GitHub whether there is a newer version; that sends nothing about you and can be turned off in Settings.

Not affiliated with the Project Reality team or EA. It contains no Project Reality or Battlefield 2 files; the icon is based on Project Reality's.


PORTUGUÊS
Assista às demos do Project Reality que você já gravou.

1. Execute o instalador ou extraia o zip inteiro para uma pasta sua.
2. Abra o PR Demo Viewer (PRDemoViewer.exe).
3. Escolha uma demo e clique em Assistir.

É preciso ter o Project Reality instalado. O programa só lê a instalação e o seu perfil do PR, nunca altera nada neles.
O que ele grava fica em %LOCALAPPDATA%\\PRDemoViewer. Para remover tudo, use Configurações > Desinstalar.
Ao abrir, ele pergunta ao GitHub se há uma versão mais nova; isso não envia nada sobre você e pode ser desligado em Configurações.

Sem ligação com a equipe do Project Reality nem com a EA. Não inclui nenhum arquivo do Project Reality nem do Battlefield 2; o ícone é baseado no do Project Reality.


ESPAÑOL
Mira las demos de Project Reality que ya grabaste.

1. Ejecuta el instalador o extrae el zip completo en una carpeta tuya.
2. Abre PR Demo Viewer (PRDemoViewer.exe).
3. Elige una demo y haz clic en Ver.

Hay que tener Project Reality instalado. El programa solo lee la instalación y tu perfil de PR; nunca cambia nada en ellos.
Lo que escribe queda en %LOCALAPPDATA%\\PRDemoViewer. Para quitarlo todo, usa Configuración > Desinstalar.
Al abrirse pregunta a GitHub si hay una versión más nueva; eso no envía nada sobre ti y se puede desactivar en Configuración.

Sin relación con el equipo de Project Reality ni con EA. No incluye ningún archivo de Project Reality ni de Battlefield 2; el icono se basa en el de Project Reality.


РУССКИЙ
Смотрите уже записанные вами демо Project Reality.

1. Запустите установщик или распакуйте весь zip-архив в свою папку.
2. Откройте PR Demo Viewer (PRDemoViewer.exe).
3. Выберите демо и нажмите «Смотреть».

Нужен установленный Project Reality. Программа только читает его файлы и ваш профиль PR и никогда ничего в них не меняет.
Всё, что она записывает, хранится в %LOCALAPPDATA%\\PRDemoViewer. Чтобы удалить всё: Настройки > Удалить программу.
При запуске она спрашивает у GitHub, есть ли новая версия; никакие данные о вас не отправляются, и это можно отключить в настройках.

Программа не связана с командой Project Reality и с EA. Она не содержит файлов Project Reality и Battlefield 2; значок основан на значке Project Reality.
"""


def digest(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def leading_notice(path):
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        match = re.match(r"(?:\s|/\*.*?\*/|//[^\n]*(?:\n|$))+", f.read(), re.DOTALL)
    if not match or not match.group().strip():
        sys.exit("no notice at the top of " + path)
    return match.group().strip() + "\n"


def check(installations):
    """Stops if any packaged file is byte for byte a file of one of the installations."""
    sizes = {}
    for root, _, files in os.walk(TARGET):
        for name in files:
            path = os.path.join(root, name)
            sizes.setdefault(os.path.getsize(path), []).append(path)
    for installation in installations:
        for root, _, files in os.walk(installation):
            for name in files:
                path = os.path.join(root, name)
                for ours in sizes.get(os.path.getsize(path), []):
                    if digest(ours) == digest(path):
                        sys.exit("STOP: " + ours + " is the same file as " + path)
        print("no file of " + installation + " in the package")


def inno_setup():
    """Inno Setup's command-line compiler: on PATH, or where its installer puts it."""
    folders = [os.environ.get(name) for name in ("ProgramFiles", "ProgramFiles(x86)")]
    folders.append(os.path.join(os.environ.get("LOCALAPPDATA", ""), "Programs"))
    for folder in filter(None, folders):
        for path in sorted(glob.glob(os.path.join(folder, "Inno Setup *", "ISCC.exe")), reverse=True):
            return path
    return shutil.which("ISCC") or sys.exit("Inno Setup not found: give its ISCC.exe with --inno")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--inno", help="Inno Setup's ISCC.exe")
    parser.add_argument("--compare", action="append", default=[], help="a game installation no file may come from")
    options = parser.parse_args()
    inno = options.inno or inno_setup()
    subprocess.run(["dotnet", "build", os.path.join(HERE, "src"), "-c", "Release", "-nologo", "-v", "q"], check=True)
    if os.path.isdir(TARGET):
        shutil.rmtree(TARGET)
    os.makedirs(os.path.join(TARGET, "engine"))
    os.makedirs(os.path.join(TARGET, "licences"))
    built = os.path.join(HERE, "src", "bin", "Release", "net472")
    for name in ("PRDemoViewer.exe", "PRDemoViewer.exe.config"):
        shutil.copy2(os.path.join(built, name), TARGET)
    for name in ENGINE_FILES:
        shutil.copy2(os.path.join(ENGINE, name), os.path.join(TARGET, "engine"))
    for name, path in LICENCES.items():
        shutil.copyfile(path, os.path.join(TARGET, "licences", name))
    for name, path in NOTICES.items():
        with open(os.path.join(TARGET, "licences", name), "w", encoding="utf-8") as f:
            f.write(leading_notice(path))
    with open(os.path.join(TARGET, "README.txt"), "w", encoding="utf-8-sig", newline="\r\n") as f:
        f.write(README)
    # The list the program's own uninstaller goes by: it deletes these files and nothing else.
    names = sorted(os.path.relpath(os.path.join(root, name), TARGET) for root, _, files in os.walk(TARGET) for name in files)
    with open(os.path.join(TARGET, "files.txt"), "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(names) + "\n")
    check(options.compare)

    archive = os.path.join(OUT, "PR-Demo-Viewer.zip")
    total = 0
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for root, _, files in os.walk(TARGET):
            for name in sorted(files):
                path = os.path.join(root, name)
                total += os.path.getsize(path)
                z.write(path, os.path.relpath(path, OUT))
    with open(os.path.join(HERE, "src", "PRDemoViewer.csproj"), encoding="utf-8") as f:
        version = re.search("<Version>(.+?)</Version>", f.read()).group(1)
    subprocess.run([inno, "/Qp", "/DVersion=" + version, os.path.join(HERE, "installer.iss")], check=True)
    print("folder %.1f MB, zip %.1f MB: %s" % (total / 1e6, os.path.getsize(archive) / 1e6, archive))


if __name__ == "__main__":
    main()
