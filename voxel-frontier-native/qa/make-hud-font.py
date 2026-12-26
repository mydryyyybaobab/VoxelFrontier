"""Compile permissively licensed DejaVu Sans HUD glyph coverage as C data.
Use only system DejaVu fonts, not browser/system-only proprietary fonts."""
from pathlib import Path
from PIL import Image, ImageFont, ImageDraw
out=Path(__file__).resolve().parents[1]/"hud-font-data.h"
glyphs=list(range(32,127))+list(range(0x400,0x460))+[0xb7,0x203a,0x2316]
cell=18
rows=(len(glyphs)+15)//16
faces=[("DejaVuSans.ttf",10),("DejaVuSans-Bold.ttf",11),("DejaVuSans-Bold.ttf",13),("DejaVuSans.ttf",11)]
with out.open("w") as f:
 f.write('/* Generated from DejaVu Sans; FONT-LICENSE.txt. */\n#ifndef VF_HUD_FONT_DATA\n#define VF_HUD_FONT_DATA\n')
 f.write(f'enum {{ HUD_FONT_CELL={cell},HUD_FONT_COLS=16,HUD_FONT_ROWS={rows},HUD_FONT_COUNT={len(glyphs)},HUD_FONT_FACES={len(faces)} }};\n')
 f.write('static const unsigned short hud_codes[HUD_FONT_COUNT]={'+','.join(str(g) for g in glyphs)+'};\n')
 for i,(name,size) in enumerate(faces):
  font=ImageFont.truetype("/usr/share/fonts/truetype/dejavu/"+name,size)
  im=Image.new("L",(cell*16,cell*rows));draw=ImageDraw.Draw(im)
  adv=[]
  for j,g in enumerate(glyphs):
   x=(j%16)*cell;y=(j//16)*cell+1
   draw.text((x+1,y),chr(g),font=font,fill=255,anchor="la")
   adv.append(round(font.getlength(chr(g))*64))
  f.write(f'static const unsigned short hud_advance_{i}[HUD_FONT_COUNT]={{'+','.join(map(str,adv))+'};\n')
  d=im.tobytes();f.write(f'static const unsigned char hud_alpha_{i}[{len(d)}]={{\n')
  for k in range(0,len(d),80):f.write(','.join(str(v) for v in d[k:k+80])+',\n')
  f.write('};\n')
 f.write('static const unsigned short *const hud_advances[]={'+','.join(f'hud_advance_{i}' for i in range(len(faces)))+'};\n')
 f.write('static const unsigned char *const hud_alphas[]={'+','.join(f'hud_alpha_{i}' for i in range(len(faces)))+'};\n#endif\n')
