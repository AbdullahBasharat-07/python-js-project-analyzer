"""Legacy runner demonstrating os.path-based sys.path addition."""
import os
import sys

sys.path.append(os.path.join(os.path.dirname(__file__), "..", "legacy_pkg"))
from legacy_pkg_mod import run_legacy


def run_job():
    """Execute legacy job."""
    return run_legacy()
