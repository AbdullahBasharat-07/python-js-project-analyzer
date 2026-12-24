"""Billing helpers (same filename as features/reports/helpers.py and utils/helpers.py)."""


def format_currency(amount):
    """Format an amount as USD."""
    return f"${amount:.2f}"


class UnusedLedger:
    """Real dead class: never instantiated anywhere."""

    def record(self):
        """Unused method on dead class."""
        return 0
