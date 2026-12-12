import sys
from PIL import ImageFont

if len(sys.argv) < 3:
    print("Usage: python3 bake_ttf.py <path/to/font.ttf> <pixel_size> [out.h] [PREFIX]")
    sys.exit(1)

ttf_path = sys.argv[1]
px_size = int(sys.argv[2])
out_path = sys.argv[3] if len(sys.argv) > 3 else "include/ttf_font_data.h"
prefix = sys.argv[4] if len(sys.argv) > 4 else "TTF"

font = ImageFont.truetype(ttf_path, px_size)

ascent, descent = font.getmetrics()
cell_h = ascent + descent + 2
cell_w = max(8, int(px_size * 0.85) + 4)

guard = f"{prefix}_FONT_DATA_H"
w_macro = f"{prefix}_GLYPH_W"
h_macro = f"{prefix}_GLYPH_H"
a_macro = f"{prefix}_ASCENT"
tbl_name = f"{prefix.lower()}_alpha_table"

with open(out_path, "w") as f:
    f.write(f"#ifndef {guard}\n#define {guard}\n\n")
    f.write("#include <stdint.h>\n\n")
    f.write(f"#define {w_macro} {cell_w}\n")
    f.write(f"#define {h_macro} {cell_h}\n")
    f.write(f"#define {a_macro} {ascent}\n\n")
    f.write("/* 8-bit coverage alpha [0..255] for ASCII 32..126 */\n")
    f.write(f"static const uint8_t {tbl_name}[95][{h_macro}][{w_macro}] = {{\n")

    for code in range(32, 127):
        ch = chr(code)
        mask = font.getmask(ch, mode="L")
        mw, mh = mask.size
        bbox = font.getbbox(ch)
        x_off = bbox[0] if bbox else 0
        y_off = bbox[1] if bbox else 0

        safe_comment = ch if ch not in (chr(92), chr(39), chr(47)) else "sym"
        f.write(f"    /* '{safe_comment}' (0x{code:02X}) */\n    {{\n")
        for r in range(cell_h):
            row_vals = []
            for c in range(cell_w):
                sx = c - x_off - 1
                sy = r - y_off - 1
                if 0 <= sx < mw and 0 <= sy < mh:
                    val = mask.getpixel((sx, sy))
                else:
                    val = 0
                row_vals.append(str(int(val)))
            f.write("        {" + ", ".join(row_vals) + "},\n")
        f.write("    },\n")

    f.write("};\n\n#endif\n")

print(f"Wrote {out_path} ({cell_w}x{cell_h} per glyph, prefix={prefix})")
