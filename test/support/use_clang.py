# Clang on every computer: GCC does not call the simulated scheduler from empty loops, so the tests would hang.
# The native platform looks for its compilers with these two SCons tools and offers no option to choose them.
import SCons.Tool.gcc
import SCons.Tool.gxx

SCons.Tool.gcc.compilers = ["clang"]
SCons.Tool.gxx.compilers = ["clang++"]
