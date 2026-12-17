"""Build in a fresh temporary directory, then run from any working directory.

  python test/Run.py                         Non-timed checks for all programs
  python test/Run.py config                  Standalone C configuration checks
  python test/Run.py --smoke                 API and one exponent per numeric path
  python test/Run.py --vectors               Fixed examples only, no sweeps
  python test/Run.py --issue 18              Regressions for one GitHub issue
  python test/Run.py --strict                Report known differences as failures
  python test/Run.py --full double --jobs 8  Long numeric sweep
  python test/Run.py speed --check           Verify benchmark inputs without timing
  python test/Run.py speed --ms 40           Time each printer for 40 ms per row

--full accepts float, double, hex or powers. With no name it runs all four.
Use --strict with --vectors to list just the example differences.
"""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent


def msvc_environment():
    if shutil.which("cl") and os.environ.get("INCLUDE") and os.environ.get("LIB"):
        return os.environ

    print("Locating the Visual Studio x64 tools...", flush=True)
    installer = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio" / "Installer"
    location = subprocess.check_output(
        [installer / "vswhere.exe", "-latest", "-prerelease", "-products", "*", "-requires",
         "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath", "-utf8"],
        encoding="utf-8-sig", timeout=5, stdin=subprocess.DEVNULL).strip()
    if not location:
        raise RuntimeError("Install the Visual Studio C++ tools or run from a developer prompt.")

    settings = subprocess.check_output(
        ["cmd.exe", "/d", "/u", "/c", "call vcvars64.bat >nul && set"],
        cwd=Path(location) / "VC" / "Auxiliary" / "Build", encoding="utf-16-le",
        timeout=15, stdin=subprocess.DEVNULL)
    env = {}
    for line in settings.splitlines():
        key, separator, value = line.partition("=")
        if key and separator:
            env[key.upper()] = value
    return env


def build_and_run(folder, env, filename, args):
    source = HERE / filename
    cpp = source.suffix == ".cpp"
    exe = folder / (source.stem + (".exe" if os.name == "nt" else ""))
    print(f"Building {filename}", flush=True)
    if os.name == "nt":
        compiler = shutil.which("cl.exe", path=env["PATH"])
        if not compiler:
            raise RuntimeError("Could not find cl.exe on the Visual Studio tool path.")
        flags = ["/EHsc", "/std:c++17"] if cpp else []
        command = [compiler, "/nologo", "/O2", *flags, str(source)]
    elif cpp:
        command = [env.get("CXX", "c++"), "-O2", "-std=c++17", "-pthread", str(source), "-o", str(exe)]
    else:
        command = [env.get("CC", "cc"), "-O2", "-std=c99", str(source), "-lm", "-o", str(exe)]
    subprocess.run(command, cwd=folder, env=env, check=True, timeout=30, stdin=subprocess.DEVNULL)
    print("Running", exe.name, *args, flush=True)
    # A timed run can request 1000 ms for each of two printers on all 19 rows.
    timeout = 45 if filename == "StbSprintfSpeed.c" and "--check" not in args else 5
    if "--full" in args:
        timeout = None
    return subprocess.run([exe, *args], cwd=folder, env=env, timeout=timeout, stdin=subprocess.DEVNULL).returncode


def main(args):
    if args == ["--help"]:
        print(__doc__)
        return 0
    env = msvc_environment() if os.name == "nt" else os.environ
    with tempfile.TemporaryDirectory(prefix="stb_sprintf-") as build:
        folder = Path(build)
        if args[:1] == ["speed"]:
            return build_and_run(folder, env, "StbSprintfSpeed.c", args[1:])
        if not args or args == ["config"]:
            status = build_and_run(folder, env, "StbSprintfConfig.c", [])
            if status or args:
                return status
            status = build_and_run(folder, env, "StbSprintfSpeed.c", ["--check"])
            if status:
                return status
        return build_and_run(folder, env, "StbSprintfTest.cpp", args)


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except KeyboardInterrupt:
        sys.exit(130)
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(str(error))
