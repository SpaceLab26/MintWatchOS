import glob, sys
from PIL import Image, ImageDraw
files = sorted(glob.glob('out/*.png'))
files = [f for f in files if 'sheet' not in f]
W, H, pad, cols = 410, 502, 24, int(sys.argv[1]) if len(sys.argv) > 1 else 4
rows = (len(files) + cols - 1) // cols
sheet = Image.new('RGB', (cols * (W + pad) + pad, rows * (H + pad) + pad), (38, 40, 40))
mask = Image.new('L', (W, H), 0); ImageDraw.Draw(mask).rounded_rectangle((0, 0, W - 1, H - 1), 56, fill=255)
for i, f in enumerate(files):
    im = Image.open(f).convert('RGB')
    x, y = pad + (i % cols) * (W + pad), pad + (i // cols) * (H + pad)
    sheet.paste(im, (x, y), mask)
sheet.save('out/sheet.png'); print(sheet.size)
