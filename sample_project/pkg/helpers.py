"""Text helpers."""
from . import consts


def slugify(text):
    """Make a url friendly name."""
    return text.lower().replace(" ", consts.SEPARATOR)


def unused_in_pkg():
    """Not used anywhere."""
    return None
