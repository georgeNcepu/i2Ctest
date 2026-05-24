from PIL import Image, ImageDraw, ImageFont
import os

chars_to_add = ['芯', '片']
font_path = r'C:\Windows\Fonts\simsun.ttc'
font_size = 16
font = ImageFont.truetype(font_path, font_size)

for ch in chars_to_add:
    img = Image.new('1', (16, 16), 0)
    draw = ImageDraw.Draw(img)
    bbox = draw.textbbox((0, 0), ch, font=font)
    w = bbox[2] - bbox[0]
    h = bbox[3] - bbox[1]
    x = (16 - w) // 2 - bbox[0]
    y = (16 - h) // 2 - bbox[1]
    img = Image.new('1', (16, 16), 0)
    draw = ImageDraw.Draw(img)
    draw.text((x, y), ch, fill=1, font=font)
    
    pixels = img.load()
    msk = []
    for row in range(16):
        byte_val = 0
        for col in range(8):
            if pixels[col, row]:
                byte_val |= (0x80 >> col)
        msk.append(byte_val)
        byte_val = 0
        for col in range(8, 16):
            if pixels[col, row]:
                byte_val |= (0x80 >> (col - 8))
        msk.append(byte_val)
    
    gb_bytes = ch.encode('gbk')
    hex_str = ','.join(f'0x{b:02X}' for b in msk)
    entry = b'"' + gb_bytes + b'",' + ','.join(f'0x{b:02X}' for b in msk).encode() + b',\r\n'
    print(f'{ch}: {hex_str}')
    
    # Add to FONT.H
    font_h_path = r'd:\Trae\i2Ctest\HardWare\LCD\FONT.H'
    with open(font_h_path, 'rb') as f:
        data = f.read()
    
    # Find end of tfont16
    search = b'\r\n};\r\n\r\n'
    idx = data.find(search, data.find(b'tfont16[]'))
    if idx == -1:
        search = b'\n};\n\n'
        idx = data.find(search, data.find(b'tfont16[]'))
    
    new_data = data[:idx] + entry + data[idx:]
    with open(font_h_path, 'wb') as f:
        f.write(new_data)
    print(f'Added {ch} to FONT.H')
