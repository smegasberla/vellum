#!/usr/bin/env python3
"""
Generates single-header drop-in distribution `dist/vellum.h` (stb / clay style).

Usage in any C99 project:
    #define VELLUM_IMPLEMENTATION
    #include "vellum.h"
"""

import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

SRC_ORDER = [
    "src/vl_internal.h",
    "src/vl_unicode_grapheme.h",
    "src/vl_core.c",
    "src/vl_style.c",
    "src/vl_anim.c",
    "src/vl_layout.c",
    "src/vl_icons.c",
    "src/vl_textedit.c",
    "src/vl_widgets.c",
    "src/vl_charts.c",
]

STRIP_INCLUDES = re.compile(r'^\s*#\s*include\s+"(vellum\.h|vl_internal\.h|vl_unicode_grapheme\.h)"\s*$', re.MULTILINE)


def read_text(rel_path):
    with open(os.path.join(ROOT, rel_path), "r", encoding="utf-8") as f:
        return f.read()


def main():
    pub_header = read_text("include/vellum.h").rstrip()
    parts = [
        "/* ==========================================================================",
        " * single_header/vellum.h — Single-Header Distribution of Vellum UI v1.0.0",
        " *",
        " * In EXACTLY ONE .c file, define VELLUM_IMPLEMENTATION before including:",
        " *     #define VELLUM_IMPLEMENTATION",
        " *     #include \"vellum.h\"",
        " *",
        " * Optional flags:",
        " *     #define VELLUM_FREESTANDING   // Zero libc (<stdlib>/<string>/<math>)",
        " * ======================================================================= */\n",
        pub_header,
        "\n\n#ifdef VELLUM_IMPLEMENTATION\n#ifndef VELLUM_IMPL_GUARD_\n#define VELLUM_IMPL_GUARD_\n",
    ]

    for rel in SRC_ORDER:
        body = STRIP_INCLUDES.sub("", read_text(rel)).strip()
        parts.append(f"\n/* ---- Begin {rel} ---- */\n{body}\n/* ---- End {rel} ---- */\n")

    parts.append("\n#endif /* VELLUM_IMPL_GUARD_ */\n#endif /* VELLUM_IMPLEMENTATION */\n")

    out_dir = os.path.join(ROOT, "single_header")
    os.makedirs(out_dir, exist_ok=True)
    out_path = os.path.join(out_dir, "vellum.h")
    content = "\n".join(parts)
    with open(out_path, "w", encoding="utf-8") as f:
        f.write(content)

    lines = content.count("\n") + 1
    print(f"Generated {out_path} ({lines} lines, {len(content) // 1024} KB)")


if __name__ == "__main__":
    main()
