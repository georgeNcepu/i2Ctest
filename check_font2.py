import re

with open(r'd:\Trae\i2Ctest\HardWare\LCD\FONT.H', 'rb') as f:
    data = f.read()

# Find all quoted 2-char entries in raw bytes
tfont16_start = data.find(b'tfont16[]')
tfont16_end = data.find(b'tfont24[]')
if tfont16_end == -1:
    tfont16_end = len(data)
tfont16_data = data[tfont16_start:tfont16_end]

entries = []
i = 0
while i < len(tfont16_data) - 3:
    if tfont16_data[i] == 0x22:
        b1 = tfont16_data[i+1]
        b2 = tfont16_data[i+2]
        if tfont16_data[i+3] == 0x22:
            if b1 > 0x80 and b2 > 0x80:
                try:
                    ch = bytes([b1, b2]).decode('gbk')
                    entries.append(ch)
                except:
                    pass
            i += 4
            continue
    i += 1

seen = set()
unique = []
for e in entries:
    if e not in seen:
        seen.add(e)
        unique.append(e)

for ch in ['芯', '片', '压', '湿', '光', '强']:
    found = ch in unique
    print(f'{ch}: {"FOUND" if found else "MISSING"}')
