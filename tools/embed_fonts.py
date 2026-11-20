#!/usr/bin/env python3
"""Embed the UI fonts and static text-fallback fonts as const uint8_t C99 arrays."""

import os
import sys

FONTS = [
    ("vl_font_inter_regular",  "web/fonts/Inter-Regular.otf"),
    ("vl_font_inter_italic",   "web/fonts/Inter-Italic.otf"),
    ("vl_font_inter_medium",   "web/fonts/Inter-Medium.otf"),
    ("vl_font_inter_semibold", "web/fonts/Inter-SemiBold.otf"),
    ("vl_font_inter_bold",     "web/fonts/Inter-Bold.otf"),
    ("vl_font_jbmono_regular", "web/fonts/JetBrainsMono-Regular.ttf"),
    ("vl_font_jbmono_medium",  "web/fonts/JetBrainsMono-Medium.ttf"),
    ("vl_font_dejavu_regular", "web/fonts/DejaVuSans.ttf"),
    ("vl_font_noto_jp_regular", "web/fonts/NotoSansJP-Subset.ttf"),
    ("vl_font_noto_emoji_regular", "web/fonts/NotoEmoji-Regular.ttf"),
    ("vl_font_noto_devanagari_regular", "web/fonts/NotoSansDevanagari-Subset.ttf"),
]


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    out_path = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "build", "vl_embedded_fonts.c")
    os.makedirs(os.path.dirname(out_path), exist_ok=True)

    total = 0
    with open(out_path, "w", encoding="utf-8") as out:
        out.write("/* Auto-generated font bundle; see web/fonts/LICENSE-* and web/fonts/ATTRIBUTIONS.md. */\n")
        out.write("#include <stdint.h>\n\n")
        for sym, rel in FONTS:
            data = open(os.path.join(root, rel), "rb").read()
            total += len(data)
            out.write(f"const unsigned int {sym}_len = {len(data)}u;\n")
            out.write(f"const uint8_t {sym}_data[{len(data)}] = {{\n")
            # Emit compact hex rows
            for i in range(0, len(data), 24):
                chunk = data[i:i + 24]
                out.write("  " + ",".join(f"0x{b:02x}" for b in chunk) + ",\n")
            out.write("};\n\n")

    print(f"Embedded {len(FONTS)} fonts ({total // 1024} KB) -> {out_path}")


if __name__ == "__main__":
    main()
