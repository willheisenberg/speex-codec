"""Build the extension from the vendored libspeex sources (see vendor/README.md)."""
import glob
import sys

from setuptools import Extension, setup

LIBSPEEX = sorted(glob.glob("vendor/speex/libspeex/*.c"))

# What upstream's configure defines (config.h); Py_LIMITED_API is set in _speex.c
define_macros = [
    ("FLOATING_POINT", None),
    ("EXPORT", ""),
    ("SPEEX_VERSION", '"1.2.1"'),
    ("SPEEX_MAJOR_VERSION", "1"),
    ("SPEEX_MINOR_VERSION", "2"),
    ("SPEEX_MICRO_VERSION", "1"),
    ("SPEEX_EXTRA_VERSION", '""'),
]
extra_compile_args = []
if sys.platform == "win32":
    define_macros.append(("USE_ALLOCA", None))  # MSVC has no variable-length arrays
else:
    define_macros.append(("VAR_ARRAYS", None))
    extra_compile_args += ["-O2", "-w"]  # upstream code: keep the build log readable

setup(
    ext_modules=[
        Extension(
            "speex_codec._speex",
            sources=["src/speex_codec/_speex.c", *LIBSPEEX],
            include_dirs=["vendor/speex/include", "vendor/speex/libspeex"],
            define_macros=define_macros,
            extra_compile_args=extra_compile_args,
            py_limited_api=True,
        )
    ],
    options={"bdist_wheel": {"py_limited_api": "cp310"}},
)
