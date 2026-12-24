"""Entry point for the nested sample project."""
import config
import services.billing.helpers
from services import reexported_fn
from services.billing.processors.tax import compute_tax
from features.reports.daily import summary
from runners import cli_runner, legacy_runner


def main():
    """Run all flows across nested folders."""
    cfg = config.load_settings()
    tax = compute_tax(100.0, cfg.get("rate", 0.1))
    print(services.billing.helpers.format_currency(tax))
    print(reexported_fn())
    print(summary.build_daily_summary())
    print(cli_runner.run_cli(), legacy_runner.run_job())


if __name__ == "__main__":
    main()
