import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess

from stage_title_update import MEMBERS, TU2_SHA256, stage_update


ROOT = Path(__file__).resolve().parents[1]
SDK = ROOT / "third_party/rexglue-sdk"
USA_XEX = "4f8b623a2a1ed06555b57da4e70411574ac962bce4b81bb100629ecc518275c2"
WINDOWS = os.name == "nt"


def run(*args):
    subprocess.run([str(arg) for arg in args], cwd=ROOT, check=True)


def executable(path):
    return path.with_suffix(".exe") if WINDOWS else path


def find_edition(digest):
    """None is the USA disc, which the sources are written for."""
    if digest == USA_XEX:
        return None
    for path in sorted((ROOT / "config/editions").glob("*.json")):
        edition = json.loads(path.read_text(encoding="utf-8"))
        if edition["xex_sha256"] == digest:
            return edition | {"id": path.stem}
    raise SystemExit("The XEX does not match any of the supported Xbox 360 retail discs.")


def relocate(text, addresses):
    text = re.sub(r"sub_(8[23][0-9A-F]{6})\b", lambda m: "sub_" + addresses.get(m[1], m[1]), text)
    return re.sub(r"(?<![\w'])0x(8[23][0-9A-Fa-f']{6,8})\b",
                  lambda m: "0x" + addresses.get(m[1].replace("'", "").upper(), m[1]), text)


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f"Expected once in the sources: {old}")
    return text.replace(old, new)


def stage_edition(edition):
    """Copy the project with the guest addresses of another disc."""
    project = ROOT / "out" / edition["id"] / "project"
    for name in ("src", "cmake"):
        shutil.rmtree(project / name, ignore_errors=True)
        shutil.copytree(ROOT / name, project / name)
    (project / "config").mkdir(exist_ok=True)
    for name in ("CMakeLists.txt", "nfsps_manifest.toml"):
        shutil.copyfile(ROOT / name, project / name)
    shutil.copyfile(ROOT / f"config/editions/{edition['id']}.toml", project / "config/tu2.toml")
    for path in (project / "src").rglob("*"):
        if path.suffix not in {".cpp", ".h"}:
            continue
        text = path.read_bytes().decode("utf-8")
        moved = relocate(text, edition["addresses"])
        if path.name == "nfsps_app.h":
            moved = replace_once(moved, "REX_CODE_SIZE == 0x9C63D4ull", f"REX_CODE_SIZE == {edition['code_size']}ull")
            moved = replace_once(moved, "config.expected_executable_version = 0x0000020B;",
                                 f"config.expected_executable_version = {edition['version']};")
        if moved != text:
            path.write_bytes(moved.encode("utf-8"))
    return project


def prepare_xex(source):
    source = source.resolve() if source else ROOT / "assets/default.xex"
    if not source.is_file():
        raise SystemExit("Put your Xbox 360 default.xex in assets/ or pass --xex PATH.")
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    edition = find_edition(digest)
    project = stage_edition(edition) if edition else ROOT
    destination = project / "assets/default.xex"
    if source != destination:
        if destination.exists():
            if hashlib.sha256(destination.read_bytes()).hexdigest() != digest:
                raise SystemExit(f"{destination} already exists and is a different executable.")
        else:
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, destination)
    return edition, project


def prepare_title_update(source, update, project, edition):
    stage_update(source.resolve() if source else Path(), update,
                 edition["tu_sha256"] if edition else TU2_SHA256, edition["members"] if edition else MEMBERS)
    patch = project / "assets/default.xexp"
    if not patch.is_file() or patch.read_bytes() != (update / "default.xexp").read_bytes():
        shutil.copyfile(update / "default.xexp", patch)


def build_recompiler(cmake, ninja_flags, jobs, cc, cxx):
    host = ROOT / "out/host"
    march = "-march=x86-64-v2" if WINDOWS else "-march=x86-64-v3"
    run(cmake, "-S", SDK, "-B", host, "-G", "Ninja", *ninja_flags, "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_C_COMPILER={cc}", f"-DCMAKE_CXX_COMPILER={cxx}",
        f"-DCMAKE_C_FLAGS={march}", f"-DCMAKE_CXX_FLAGS={march}",
        "-DREXGLUE_BUILD_TESTS=OFF",
        f"-DREXGLUE_USE_D3D12={'ON' if WINDOWS else 'OFF'}",
        f"-DREXGLUE_USE_VULKAN={'OFF' if WINDOWS else 'ON'}")
    run(cmake, "--build", host, "--target", "rexglue", "--parallel", jobs)
    return executable(SDK / "out" / ("win-amd64" if WINDOWS else "linux-amd64") / "rexglue")


def main():
    parser = argparse.ArgumentParser(description="Generate and build ProStreet NX for Nintendo Switch.")
    parser.add_argument("--xex", type=Path)
    parser.add_argument("--tu", type=Path, help="Your Title Update 2 package.")
    parser.add_argument("--devkitpro", type=Path, default=os.environ.get("DEVKITPRO", "/opt/devkitpro"))
    parser.add_argument("--nvk", type=Path, default=os.environ.get("REXGLUE_SWITCH_NVK_SDK"))
    parser.add_argument("--rexglue", type=Path, help="Use an already built copy of the bundled host recompiler.")
    parser.add_argument("--cmake", default="cmake", help="Path to the host CMake executable.")
    parser.add_argument("--ninja", type=Path, help="Path to the host Ninja executable.")
    parser.add_argument("--cc", default="clang" if WINDOWS else "clang-20")
    parser.add_argument("--cxx", default="clang++" if WINDOWS else "clang++-20")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--lto", action="store_true")
    parser.add_argument("--configure-only", action="store_true")
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error("--jobs must be positive.")
    cmake = shutil.which(args.cmake)
    if not cmake:
        parser.error("CMake is missing. Put it on PATH or pass --cmake.")
    if WINDOWS:
        capabilities = json.loads(subprocess.check_output([cmake, "-E", "capabilities"], text=True))
        if not any(generator["name"] == "NMake Makefiles" for generator in capabilities["generators"]):
            parser.error("Use native Windows CMake. The MSYS2 CMake cannot handle the Windows build paths.")
    ninja_flags = [f"-DCMAKE_MAKE_PROGRAM={args.ninja.resolve()}"] if args.ninja else []
    if not args.nvk or not (args.nvk.resolve() / "lib/libvulkan.a").is_file():
        parser.error("--nvk must point to the Switch NVK SDK directory containing lib/libvulkan.a.")
    kit = args.devkitpro.resolve()
    for path in ("devkitA64/bin/aarch64-none-elf-g++", "tools/bin/elf2nro", "tools/bin/nacptool"):
        if not executable(kit / path).is_file():
            parser.error(f"Required devkitPro program is missing: {executable(kit / path)}")
    if not (kit / "libnx/switch.specs").is_file():
        parser.error("devkitPro is missing libnx.")
    os.environ["DEVKITPRO"] = kit.as_posix()
    if not (SDK / "thirdparty/xxHash/xxhash.h").is_file():
        parser.error("Run scripts/fetch_dependencies.py first.")
    edition, project = prepare_xex(args.xex)
    build = ROOT / "out" / (edition["id"] if edition else ".") / "switch"
    prepare_title_update(args.tu, build / "tu", project, edition)
    print(f"Disc: {edition['name'] if edition else 'USA'}")
    recompiler = (args.rexglue.resolve() if args.rexglue else
                  build_recompiler(cmake, ninja_flags, args.jobs, args.cc, args.cxx))
    if not recompiler.is_file():
        parser.error(f"The host recompiler was not found: {recompiler}")
    run(recompiler, "codegen", project / "nfsps_manifest.toml")
    # config/function_order.ld lists the functions of the USA disc.
    options = [f"-DREXSDK_DIR={SDK.as_posix()}", "-DNFSPS_FUNCTION_ORDER=OFF"] if edition else []
    run(cmake, "-S", project, "-B", build, "-G", "Ninja", *ninja_flags, "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_TOOLCHAIN_FILE={ROOT / 'cmake/switch-devkitA64.cmake'}", f"-DDEVKITPRO={kit}",
        f"-DREXGLUE_SWITCH_NVK_SDK={args.nvk.resolve()}", "-DREXGLUE_BUILD_TESTS=OFF", *options,
        f"-DNFSPS_SWITCH_LTO={'ON' if args.lto else 'OFF'}")
    if not args.configure_only:
        run(cmake, "--build", build, "--target", "nfsps", "--parallel", args.jobs)
        print(build / "nfsps.nro")
        print(f"Copy {build / 'tu'} next to nfsps.nro on the SD card.")


if __name__ == "__main__":
    main()
