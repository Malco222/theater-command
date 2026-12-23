python3 ride.py | grep cloth, ; python3 squad.py 2 && node render.js after.json after.png after_front.json after_front.png before.json before.png before_front.json before_front.png | grep -c tris; python3 pair.py
python3 -c "
from PIL import Image
a=Image.open('after.png').convert('RGB'); f=Image.open('after_front.png').convert('RGB'); o=Image.new('RGB',(1900,1080)); o.paste(a.crop((1150,560,2000,1440)).resize((950,983)),(0,0)); o.paste(f.crop((1050,480,1900,1440)).resize((950,1073)),(950,0)); o.save('v.png')"
