from PIL import Image

# Open the 32x32 browser PNG icon
img = Image.open("browser.png").convert("RGBA")
width, height = img.size

print(f"Processing {width}x{height} icon...")

# Generate C header file with raw pixel array
with open("include/browser_icon.h", "w") as f:
    f.write("#ifndef BROWSER_ICON_H\n#define BROWSER_ICON_H\n\n")
    f.write(f"unsigned int browser_icon_data[{width * height}] = {{\n    ")
    
    pixels = list(img.getdata())
    for i, p in enumerate(pixels):
        r, g, b, a = p
        # Pack into 32-bit ARGB / XRGB format
        val = (a << 24) | (r << 16) | (g << 8) | b
        f.write(f"0x{val:08X}, ")
        if (i + 1) % 8 == 0:
            f.write("\n    ")
            
    f.write("\n};\n\n#endif\n")
print("Successfully generated include/browser_icon.h!")
