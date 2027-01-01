"""What a cheap camera and twenty years of passing around do to the four pictures: resave.py <folder with the pictures> <Source/Art>"""
import io, sys
import numpy as np
from PIL import Image, ImageEnhance, ImageFilter
SEGMENTS = {'0':'abcdef','1':'bc','2':'abged','3':'abgcd','4':'fgbc','5':'afgcd','6':'afgedc','7':'abc','8':'abcdefg','9':'abcdfg'}
def stamp(px, text, x, y, s):  # the orange date
    def bar(x0, y0, x1, y1):
        px[y0-1:y1+1, x0-1:x1+1] = px[y0-1:y1+1, x0-1:x1+1]*.5 + np.array([200,60,0])*.5; px[y0:y1, x0:x1] = [255,150,40]
    for c in text:
        w, h, t = 7*s, 13*s, 2*s
        for seg in SEGMENTS.get(c, ''):
            bar(*{'a':(x,y,x+w,y+t),'b':(x+w-t,y,x+w,y+h//2),'c':(x+w-t,y+h//2,x+w,y+h),'d':(x,y+h-t,x+w,y+h),'e':(x,y+h//2,x+t,y+h),'f':(x,y,x+t,y+h//2),'g':(x,y+h//2-1,x+w,y+h//2+t-1)}[seg])
        if c == "'": bar(x+2, y, x+4, y+4)
        if c == ':': bar(x+2, y+4, x+4, y+6); bar(x+2, y+9, x+4, y+11)
        x += {"'":6, ':':7, ' ':8}.get(c, 10*s)
rng = np.random.default_rng(4)
# none of these is a date
for name, date in (('field',"04 31 '03"),('hallway',"02 30 '01"),('pool',"13 07 '04"),('mall',"00 00 '99")):
    a = np.asarray(Image.open(f'{sys.argv[1]}/{name}.png').convert('RGB').filter(ImageFilter.GaussianBlur(.8))).astype(float)
    h, w, _ = a.shape; y, x = np.mgrid[0:h, 0:w]; r = np.hypot((x-w/2)/(w/2), (y-h/2)/(h/2)*.6)
    a *= (1.10 - .42*np.clip(r-.25, 0, 1)**1.4)[..., None]                    # a flash that doesn't reach the corners
    a = 255*(a/255)**.94*np.array([1.03,1.0,.93]) + np.array([5,4,9])
    a += rng.normal(0, 5.5, (h//2+1, w//2+1, 3)).repeat(2, 0).repeat(2, 1)[:h, :w]*np.array([1.2,.7,1.4]) + rng.normal(0, 3, (h, w, 1))
    a = np.clip(a, 0, 255); a[:, 2:, 0], a[:, :-2, 2] = a[:, :-2, 0].copy(), a[:, 2:, 2].copy()  # its lens
    stamp(a, date, w-122, h-36, 1)
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)); made = 0
    for level, (times, quality, scale) in enumerate(((1,62,1.0),(6,22,.75),(16,12,.5),(40,6,.34))):
        while made < times:
            size = (int(w*scale), int(h*scale)); b = im.resize(size, Image.BILINEAR); b = b.transform(size, Image.AFFINE, (1,0,made%3-1,0,1,made%2))  # nobody crops it the same way twice
            f = io.BytesIO(); ImageEnhance.Color(ImageEnhance.Contrast(b).enhance(1.012)).enhance(1.02).save(f, 'JPEG', quality=quality, subsampling=2); f.seek(0); im = Image.open(f).convert('RGB').resize((w, h), Image.BILINEAR); made += 1
        im.save(f'{sys.argv[2]}/reckoning_{name}{level}.jpg', quality=(80,70,60,60)[level], subsampling=0)
