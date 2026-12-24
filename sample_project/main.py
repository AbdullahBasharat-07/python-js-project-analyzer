"""Small demo program: the entry point of the sample project."""
from calc import Calculator, add
import report
import api
from pkg import slugify


def main():
    """Run the demo."""
    calc = Calculator()
    print(add(2, 3), calc.run(4), slugify("Hello World"))
    print(report.build_report([1, 2, 3]), api.handle("ping"))


if __name__ == "__main__":
    main()
