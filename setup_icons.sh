#!/bin/bash
echo "=== Strata OS Icon Pipeline Setup ==="

# 1. Create convert.py with robust batch processing
cat << 'CONVERT_EOF' > convert.py
import os
from pathlib import Path
from PIL import Image

def batch_convert_icons():
    icon_dir = Path(".")
    # Target your icon assets (computer, recycle, Notepad, Terminal, Taskmgr, etc.)
    png_files = list(icon_dir.glob("*.png"))
    
    if not png_files:
        print("[WARNING] No .png icon files found in the directory.")
        return

    for png_path in png_files:
        if png_path.name == "wallpaper.png":
            continue # Skip wallpaper as it has its own pipeline
            
        raw_path = png_path.with_suffix(".raw")
        print(f"[CONVERT] Processing {png_path.name} -> {raw_path.name}...")
        
        with Image.open(png_path) as img:
            img = img.convert("RGBA")
            # Optional: Resize to uniform 64x64 dimensions for clean retro detail
            img = img.resize((64, 64), Image.Resampling.NEAREST)
            
            with open(raw_path, "wb") as f:
                f.write(img.tobytes())

    print("[SUCCESS] All icons successfully converted to raw binary format!")

if __name__ == "__main__":
    batch_convert_icons()
CONVERT_EOF

echo "[SETUP] Running convert.py to generate .raw assets..."
./venv/bin/python convert.py

echo "[SUCCESS] Icon pipeline ready!"
