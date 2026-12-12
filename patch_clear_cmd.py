with open("kernel/shell.c", "r") as f:
    code = f.read()

# Find where clear is handled and update it
old_snippet = """string_compare(cmd_buffer, "clear")"""

if old_snippet in code:
    # Let's replace the clear block with one that resets cursor and fills the text box area with background color
    patch_target = """    else if (string_compare(cmd_buffer, "clear") == 0) {
        cur_y = TEXT_START_Y;
        cur_x = TEXT_START_X;
        // Clear the text window area (from TEXT_START_Y to TEXT_MAX_Y)
        for (int y = TEXT_START_Y; y < TEXT_MAX_Y; y++) {
            for (int x = TEXT_START_X; x < TEXT_MAX_X; x++) {
                vbe_putpixel(x, y, 0x000000); // Black background
            }
        }
    }"""
    
    # Find the existing clear block or add it
    print("Patching clear command...")
fi
