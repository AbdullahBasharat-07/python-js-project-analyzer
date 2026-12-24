"""Basic calculator functions."""
import math
import utils


def add(a, b):
    """Add two numbers."""
    utils.log("add")
    return a + b


def sub(a, b):
    """Subtract b from a."""
    return a - b


def old_divide(a, b):
    """Old division helper that nobody calls any more."""
    return a / b


class Calculator:
    """Keeps a running total."""

    def run(self, x):
        """Add x to the total."""
        return add(x, 1)

    def unused_method(self):
        """Never called."""
        return 0
