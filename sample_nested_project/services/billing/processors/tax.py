"""Tax processor module at 3 levels of nesting."""
from . import rates
from ..helpers import format_currency as fmt_curr
from ...shared import reexported_fn


def load_tax_rules():
    """Load YAML tax rules."""
    with open("config/rules.yaml", "r", encoding="utf-8") as fh:
        return fh.read()


class TaxCalculator:
    """Used cross-folder by features/reports/daily/summary.py."""

    def calculate(self, amount):
        """Calculate tax and format label."""
        try:
            _ = load_tax_rules()
        except:
            pass
        return fmt_curr(amount * rates.get_base_rate())

    def deprecated_rate(self):
        """Real dead method: never called anywhere."""
        return 0.05


def compute_tax(amount, rate):
    """Used cross-folder by main.py."""
    _ = reexported_fn()
    return round(amount * rate, 2)


def unused_tax_discount():
    """Real dead function: never called anywhere."""
    return 0.0
