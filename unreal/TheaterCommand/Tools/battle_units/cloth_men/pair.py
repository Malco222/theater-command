from PIL import Image,ImageDraw,ImageFont
import sys,os
import sys; out=(sys.argv[1] if len(sys.argv)>1 else 'pictures')+'/'; os.makedirs(out,exist_ok=True); F=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',46)
for n,b,a,box in(('1-before-after-behind','before','after',(120,300,2440,1440)),('2-before-after-front','before_front','after_front',(560,240,2300,1440))):
    I=[Image.open(f'{k}.png').convert('RGB').crop(box) for k in(b,a)]; w,h=I[0].size; g=14; o=Image.new('RGB',(w,h*2+g),(20,20,20)); d=ImageDraw.Draw(o)
    for i,(x,t) in enumerate(zip(I,('BEFORE: in your game today','AFTER: the new soldiers'))):
        y=i*(h+g); o.paste(x,(0,y)); tw=d.textlength(t,font=F); d.rectangle((24,y+22,24+tw+40,y+22+70),fill=(20,20,20)); d.text((44,y+30),t,font=F,fill=(245,240,225))
    o.save(out+n+'.jpg',quality=90); o.resize((w//2,h+g//2)).save(f'v_{n[0]}.png')
