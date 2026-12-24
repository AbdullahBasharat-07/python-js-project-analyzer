"""Report helpers in a namespace package (no __init__.py) with a colliding filename."""
import os


def format_report(title, rows):
    """Used by features/reports/daily/summary.py; reads invoice HTML template."""
    with open("templates/invoice.html", "r", encoding="utf-8") as tpl:
        header = tpl.read().strip()
    return f"{header} | {title}: {len(rows)}"
