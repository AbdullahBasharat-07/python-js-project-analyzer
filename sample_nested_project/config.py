"""Root configuration loader using JSON file."""
import json


def load_settings():
    """Load settings from data/settings.json."""
    with open("data/settings.json", "r", encoding="utf-8") as fh:
        return json.load(fh)
