"""CLI runner demonstrating Path-based sys.path addition and subprocess script execution."""
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "extra_libs"))
import custom_math


def run_cli():
    """Run export script and call custom_math."""
    subprocess.run(["bash", "scripts/export.sh"], check=False)
    return custom_math.custom_add(1, 2)
