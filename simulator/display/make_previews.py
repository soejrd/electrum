"""Optional development artifact generator; requires Pillow, never used at runtime."""
from PIL import Image, ImageDraw
from pathlib import Path
import json
here=Path(__file__).resolve().parent
frames=(here/'native-frames.bin').read_bytes()
fixtures=json.loads((here/'fixtures.json').read_text())
reference=Image.open(here.parent.parent/'reference/md-display-01.png').convert('RGB')
canvas=Image.new('RGB',(1072,1200),(25,29,29));draw=ImageDraw.Draw(canvas)
for row,index in enumerate([0,2,3,5]):
    frame=frames[index*1024:(index+1)*1024];image=Image.new('1',(128,64))
    for y in range(64):
        for x in range(128):
            image.putpixel((x,y),255 if (frame[(y//8)*128+x]>>(y%8))&1 else 0)
    image.resize((1024,512),Image.Resampling.NEAREST).save(here/'previews'/f'{index+1:02d}.png')
    draw.text((12,row*300+6),'Supplied reference',fill='white')
    draw.text((548,row*300+6),fixtures[index]['name'],fill='white')
    canvas.paste(reference.resize((512,256),Image.Resampling.NEAREST),(12,row*300+26))
    canvas.paste(image.convert('RGB').resize((512,256),Image.Resampling.NEAREST),(548,row*300+26))
canvas.save(here/'previews/source-review.png')
