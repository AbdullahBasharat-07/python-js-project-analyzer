import calc
import report


def handle(request):
    return report.title() + str(calc.sub(5, 2)) + request
