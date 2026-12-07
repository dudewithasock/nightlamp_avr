# PlatformIO pre-script for env:native.
#
# The host compiler may default to an older C++ standard (Apple clang still defaults to C++14).
# build_flags would also be passed to the C compiler (Unity is C), which rejects -std=gnu++17,
# so the flag is added to CXXFLAGS only.
Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

env.Append(CXXFLAGS=["-std=gnu++17"])  # noqa: F821
