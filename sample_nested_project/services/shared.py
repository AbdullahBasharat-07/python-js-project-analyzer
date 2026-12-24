"""Shared service utilities."""


def reexported_fn():
    """Re-exported through services/__init__.py and called in main.py."""
    return "shared-ok"
