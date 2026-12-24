"""Daily summary at 3 levels of nesting without __init__.py."""
import csv
from pathlib import Path
from services.billing.processors.tax import TaxCalculator
from ..helpers import format_report
from utils.helpers import clean_label


def build_daily_summary():
    """Build daily summary using cross-folder TaxCalculator, clean_label, and template.csv."""
    csv_path = Path(__file__).resolve().parent / "template.csv"
    rows = []
    with csv_path.open("r", encoding="utf-8") as fh:
        for row in csv.reader(fh):
            rows.append(row)
    calc = TaxCalculator()
    title = clean_label("Daily Summary " + calc.calculate(50.0))
    return format_report(title, rows)
