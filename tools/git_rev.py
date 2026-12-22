# PlatformIO pre-script: puts the git commit into the firmware as BUILD_GIT, for
# the UART boot line. "+dirty" means the working tree had uncommitted changes.
import subprocess
Import("env")
try:
    rev = subprocess.check_output(
        ["git", "describe", "--always", "--dirty=+dirty", "--abbrev=7", "--exclude", "*"],
        cwd=env["PROJECT_DIR"], text=True).strip()
except Exception:
    rev = "unknown"
env.Append(CPPDEFINES=[("BUILD_GIT", env.StringifyMacro(rev))])
print("BUILD_GIT =", rev)
