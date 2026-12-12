import os
from pathlib import Path
from PIL import Image

def convert_and_fix_channels():
    icon_dir = Path(".")
    
    for png_path in icon_dir.glob("*.png"):
        if png_path.name.lower() == "wallpaper.png":
            continue
            
        raw_path = png_path.with_suffix(".raw")
        print(f"[CONVERT] Processing and fixing color channels for {png_path.name} -> {raw_path.name}...")
        
        with Image.open(png_path) as img:
            img = img.convert("RGBA")
            img = img.resize((64, 64), Image.Resampling.NEAREST)
            
            # Swap Red and Blue channels to match VBE framebuffer format (BGRA)
            r, g, b, a = img.split()
            img = Image.merge("RGBA", (b, g, r, a))
            
            with open(raw_path, "wb") as f:
                f.write(img.tobytes())

    print("[SUCCESS] All icons converted with corrected color channels!")

if __name__ == "__main__":
    convert_and_fix_channels()
