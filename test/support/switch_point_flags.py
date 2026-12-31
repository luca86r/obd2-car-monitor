"""Prints the compiler flag that calls __sanitizer_cov_trace_pc() in every branch, empty loops included."""
import subprocess

compiler = subprocess.run(["g++", "--version"], capture_output=True, text=True).stdout
print("-fsanitize-coverage=" + ("trace-pc,no-prune" if "clang" in compiler else "trace-pc"))
