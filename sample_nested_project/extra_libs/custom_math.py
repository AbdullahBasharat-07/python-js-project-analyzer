"""Custom math library loaded via sys.path and calling a native DLL via ctypes."""
import ctypes


def custom_add(a, b):
    """Add two numbers after referencing native library."""
    _lib = ctypes.CDLL("native/fastmath.dll")
    return a + b
